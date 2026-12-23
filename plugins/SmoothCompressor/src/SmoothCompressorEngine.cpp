#include "SmoothCompressorEngine.h"

namespace ofx::smoothcompressor
{
double Engine::kneeDb (int character, double ratio) noexcept
{
    return character == kOptoChar ? std::clamp (4.0 + 1.5 * ratio, 6.0, 24.0) : 2.0;
}

double Engine::syncBeats (int index) noexcept
{
    static constexpr double beats[8] = { 0.0, 0.0625, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0 };
    return beats[std::clamp (index, 0, 7)];
}

double Engine::gainReduction (double level, double thr, double ratio, double knee) noexcept
{
    return std::max (0.0, -dsp::compressorGainDb (level, thr, std::max (1.0, ratio), knee));
}

void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    env.setRelease (10.0, fs);
    memory.prepare (fs, 500.0);
    for (auto& a : analog)
        a.prepare (fs);
    for (auto& a : warmStage)
        a.prepare (fs);
    limiter.prepare (fs, 60.0);
    limiter.setCeilingDb (-0.1);
    for (auto* s : { &smThr, &smRatio, &smMakeup, &smMix, &smOut, &smAnalog })
        s->setTime (10.0, fs);
    reset();
}

void Engine::reset()
{
    env.reset();
    memory.reset();
    for (auto& a : analog)
        a.reset();
    for (auto& a : warmStage)
        a.reset();
    limiter.reset();
    for (auto* s : { &smThr, &smRatio, &smMakeup, &smMix, &smOut, &smAnalog })
        s->reset();
    gr = 0.0;
    onsetTimer = 0;
    armed = true;
}

void Engine::process (const float* v, float* l, float* r, int n, double bpm, BlockMeters& m)
{
    const int character = (int) v[pCharacter];
    const bool warm = (int) v[pTone] == kWarm;
    const bool autoRel = v[pAutoRelease] > 0.5f;
    const bool limiterOn = v[pLimiter] > 0.5f;
    const int sync = (int) v[pSync];
    const double ratioT = v[pRatio];
    const double attC = dsp::timeToCoefficient (v[pAttack], fs);
    const int punchSamples = (int) std::lround (v[pPunch] * 0.01 * 0.030 * fs);

    double relBase = v[pRelease];
    if (sync > 0)
        relBase = std::clamp (syncBeats (sync) * 60000.0 / std::clamp (bpm, 20.0, 999.0), 1.0, 8000.0);

    double autoMk = 0.0;
    if (v[pAutoMakeup] > 0.5f)
        autoMk = std::clamp (-v[pThreshold] * (1.0 - 1.0 / ratioT) * 0.5, 0.0, 30.0);
    const double makeupT = v[pMakeup] + autoMk;
    double grMax = 0.0, limMax = 0.0;

    for (int i = 0; i < n; ++i)
    {
        const double thr = smThr.step (v[pThreshold]);
        const double ratio = smRatio.step (ratioT);
        const double mk = kit::lin (smMakeup.step (makeupT));
        const double mix = smMix.step (v[pMix] * 0.01);
        const double outG = kit::lin (smOut.step (v[pOutGain]));
        const double analogAmt = smAnalog.step (v[pAnalog] * 0.01);

        const double dry[2] = { (double) l[i], (double) r[i] };
        m.inPeak[0] = std::max (m.inPeak[0], std::abs (dry[0]));
        m.inPeak[1] = std::max (m.inPeak[1], std::abs (dry[1]));

        env.process (std::max (std::abs (dry[0]), std::abs (dry[1])));
        double target = gainReduction (env.levelDb(), thr, ratio, kneeDb (character, ratio));

        // punch: let the first milliseconds of a new transient through before the reduction starts
        if (target < 0.3 && gr < 0.3)
            armed = true;
        else if (target >= 0.3 && armed)
        {
            armed = false;
            onsetTimer = punchSamples;
        }
        if (onsetTimer > 0)
        {
            --onsetTimer;
            target = 0.0;
        }

        double rel = relBase;
        const double avg = memory.update (gr);
        if (autoRel && sync == 0)
            rel = 40.0 + 1000.0 * std::min (1.0, avg / 8.0);
        if (sync == 0) // a synced release is exactly the musical length; the character only shapes the free one
        {
            if (character == kOptoChar)
                rel *= 1.0 + gr / 12.0;
            else
                rel *= 0.5 + 0.5 * std::min (1.0, gr / 10.0);
        }
        gr = kit::smoothGr (gr, target, attC, dsp::timeToCoefficient (rel, fs));
        grMax = std::max (grMax, gr);
        const double g = std::pow (10.0, -gr * 0.05);

        double y[2];
        for (int c = 0; c < 2; ++c)
        {
            double w = dry[c] * g;
            if (warm && gr > 0.01) // harmonics generated at the input level, scaled with the gain: proportional to the reduction
                w += g * (warmStage[c].process (dry[c], 0.004 * gr, 0.03 * gr) - dry[c]);
            const double even = 0.08 * analogAmt, odd = 2.0 * analogAmt;
            if (even > 0.0 || odd > 0.0)
                w = analog[c].process (w, even, odd);
            w += analog[c].hiss (analogAmt, gr);
            y[c] = w * mk * outG;
        }
        if (limiterOn)
        {
            const double lg = limiter.process (std::max (std::abs (y[0]), std::abs (y[1])));
            y[0] *= lg;
            y[1] *= lg;
            limMax = std::max (limMax, limiter.reductionDb());
        }
        const double o0 = kit::guard (dry[0] * (1.0 - mix) + y[0] * mix);
        const double o1 = kit::guard (dry[1] * (1.0 - mix) + y[1] * mix);
        l[i] = (float) o0;
        r[i] = (float) o1;
        m.outPeak[0] = std::max (m.outPeak[0], std::abs (o0));
        m.outPeak[1] = std::max (m.outPeak[1], std::abs (o1));
    }
    m.gr[0] = grMax;
    m.gr[1] = limMax;
}
} // namespace ofx::smoothcompressor
