#include "VCACompressorEngine.h"

namespace ofx::vcacompressor
{
namespace
{
    constexpr double kBusRatios[] = { 1.5, 2.0, 4.0, 10.0, 20.0 };
    constexpr double kBusAttacks[] = { 0.1, 0.3, 1.0, 3.0, 10.0, 30.0 };
    constexpr double kBusReleases[] = { 100.0, 300.0, 600.0, 1200.0 };
    constexpr double kKneeDb[] = { 0.0, 6.0, 14.0 };
    constexpr double kHpfHz[] = { 0.0, 60.0, 90.0, 150.0 };
}

double Engine::effectiveRatio (int model, double ratio)
{
    if (model == kModelStepped)
        return kit::snapLog (ratio, kBusRatios, 5);
    if (model == kModelPeak)
        return std::clamp (ratio, 1.5, 10.0);
    return std::clamp (ratio, 1.0, 20.0);
}

double Engine::effectiveAttack (int model, double ms)
{
    return model == kModelStepped ? kit::snapLog (ms, kBusAttacks, 6) : std::clamp (ms, 0.1, 100.0);
}

double Engine::effectiveRelease (int model, double ms)
{
    return model == kModelStepped ? kit::snapLog (ms, kBusReleases, 4) : std::clamp (ms, 10.0, 3000.0);
}

void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    for (auto& c : ch)
    {
        c.peak.setRelease (10.0, fs);
        c.rms.setTime (10.0, fs);
        c.memory.prepare (fs, 500.0);
        c.analog.prepare (fs);
    }
    for (auto* s : { &smThreshold, &smRatio, &smMakeup, &smMix, &smOut })
        s->setTime (10.0, fs);
    lastHpf = -1;
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
    {
        c.hp.reset();
        c.tiltLow.reset();
        c.tiltHigh.reset();
        c.peak.reset();
        c.rms.reset();
        c.memory.reset();
        c.analog.reset();
        c.gr = c.lastWet = 0.0;
    }
    for (auto* s : { &smThreshold, &smRatio, &smMakeup, &smMix, &smOut })
        s->reset();
}

void Engine::updateFilters (int hpfIndex, bool scTilt)
{
    if (hpfIndex == lastHpf && scTilt == lastScTilt)
        return;
    lastHpf = hpfIndex;
    lastScTilt = scTilt;
    const auto hp = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, kHpfHz[hpfIndex] > 0.0 ? kHpfHz[hpfIndex] : 20.0, 0.707);
    // sidechain tilt: a gentle tilt (low shelf cut, high shelf boost) so low frequencies trigger less
    const auto lo = dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 180.0, 0.6, scTilt ? -9.0 : 0.0);
    const auto hi = dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 3000.0, 0.6, scTilt ? 5.0 : 0.0);
    for (auto& c : ch)
    {
        c.hp.setCoeffs (hp);
        c.tiltLow.setCoeffs (lo);
        c.tiltHigh.setCoeffs (hi);
    }
}

void Engine::process (const float* v, float* l, float* r, int n, double, BlockMeters& m)
{
    const int model = (int) v[pModel];
    const double kneeDb = kKneeDb[std::clamp ((int) v[pKnee], 0, 2)];
    const bool feedback = (int) v[pTopology] == kFeedback;
    const int link = (int) v[pLink];
    const bool autoRel = v[pAutoRelease] > 0.5f;
    const bool autoMk = v[pAutoMakeup] > 0.5f;
    const int hpfIndex = std::clamp ((int) v[pScHpf], 0, 3);
    const bool useHpf = hpfIndex > 0;
    updateFilters (hpfIndex, v[pScTilt] > 0.5f);

    const double ratioT = effectiveRatio (model, v[pRatio]);
    const double attMs = effectiveAttack (model, v[pAttack]);
    const double relMs = effectiveRelease (model, v[pRelease]);
    const double thrT = v[pThreshold];
    const double analogAmt = v[pAnalog] * 0.01;
    const bool classic = model == kModelRms;
    const double attCoeffBase = dsp::timeToCoefficient (attMs, fs);
    const double relCoeffFixed = dsp::timeToCoefficient (relMs, fs);
    double autoMkDb = 0.0;
    if (autoMk)
        autoMkDb = std::clamp (-thrT * (1.0 - 1.0 / ratioT) * 0.5, 0.0, 30.0);
    const double makeupT = v[pMakeup] + autoMkDb;

    double grMax = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double thr = smThreshold.step (thrT);
        const double ratio = smRatio.step (ratioT);
        const double mk = kit::lin (smMakeup.step (makeupT));
        const double mix = smMix.step (v[pMix] * 0.01);
        const double outG = kit::lin (smOut.step (v[pOutGain]));

        const double dry[2] = { (double) l[i], (double) r[i] };
        m.inPeak[0] = std::max (m.inPeak[0], std::abs (dry[0]));
        m.inPeak[1] = std::max (m.inPeak[1], std::abs (dry[1]));

        double a[2] = { dry[0], dry[1] };
        if (link == kMidSide)
        {
            a[0] = 0.5 * (dry[0] + dry[1]);
            a[1] = 0.5 * (dry[0] - dry[1]);
        }

        double level[2];
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            double det = feedback ? s.lastWet : a[c];
            if (useHpf)
                det = s.hp.process (det);
            det = s.tiltHigh.process (s.tiltLow.process (det));
            if (classic)
            {
                s.rms.process (det);
                level[c] = s.rms.levelDb();
            }
            else
            {
                s.peak.process (det);
                level[c] = s.peak.levelDb();
            }
        }
        if (link == kStereo)
            level[0] = level[1] = std::max (level[0], level[1]);

        double wet[2];
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            const double target = kit::grDb (level[c], thr, ratio, kneeDb);
            double attC = attCoeffBase;
            if (classic && target > s.gr) // rate-dependent: the further above, the faster
                attC = dsp::timeToCoefficient (attMs / (1.0 + (target - s.gr) / 6.0), fs);
            double relC = relCoeffFixed;
            const double avg = s.memory.update (s.gr);
            if (autoRel)
                relC = dsp::timeToCoefficient (40.0 + 1100.0 * std::min (1.0, avg / 8.0), fs);
            s.gr = kit::smoothGr (s.gr, target, attC, relC);
            const double g = std::pow (10.0, -s.gr * 0.05);
            double y = a[c] * g;
            s.lastWet = y;
            if (analogAmt > 0.0)
                y = s.analog.process (y, 0.12 * analogAmt, 0.0) + s.analog.hiss (analogAmt, s.gr);
            wet[c] = y * mk;
            grMax = std::max (grMax, s.gr);
        }
        if (link == kMidSide)
        {
            const double w0 = wet[0] + wet[1], w1 = wet[0] - wet[1];
            wet[0] = w0;
            wet[1] = w1;
        }
        const double o0 = kit::guard ((dry[0] * (1.0 - mix) + wet[0] * mix) * outG);
        const double o1 = kit::guard ((dry[1] * (1.0 - mix) + wet[1] * mix) * outG);
        l[i] = (float) o0;
        r[i] = (float) o1;
        m.outPeak[0] = std::max (m.outPeak[0], std::abs (o0));
        m.outPeak[1] = std::max (m.outPeak[1], std::abs (o1));
    }
    m.gr[0] = grMax;
    m.gr[1] = std::max (ch[0].gr, ch[1].gr);
}
} // namespace ofx::vcacompressor
