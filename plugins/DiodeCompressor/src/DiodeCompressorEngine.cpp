#include "DiodeCompressorEngine.h"

namespace ofx::diodecompressor
{
void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    for (auto& c : ch)
        c.analog.prepare (fs);
    env.setRelease (3.0, fs);
    limiter.prepare (fs, 100.0);
    for (auto* s : { &smIn, &smOut, &smMix, &smThr, &smAnalog })
        s->setTime (10.0, fs);
    lastDeEss = -1;
    reset();
}

void Engine::reset() noexcept
{
    for (auto& c : ch)
    {
        c.emphasis.reset();
        c.analog.reset();
    }
    env.reset();
    limiter.reset();
    for (auto* s : { &smIn, &smOut, &smMix, &smThr, &smAnalog })
        s->reset();
    gr = 0.0;
}

void Engine::process (const float* v, float* l, float* r, int n, double, BlockMeters& m)
{
    static constexpr double kEmphasisHz[] = { 0.0, 4000.0, 6000.0, 8000.0, 10000.0 };
    const int deEss = std::clamp ((int) v[pDeEss], 0, 4);
    if (deEss != lastDeEss)
    {
        lastDeEss = deEss;
        if (deEss > 0)
        {
            const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, kEmphasisHz[deEss], 0.9, 12.0);
            ch[0].emphasis.setCoeffs (c);
            ch[1].emphasis.setCoeffs (c);
        }
    }
    const double ratio = v[pRatio];
    const double attC = dsp::timeToCoefficient (v[pAttack], fs);
    const double relC = dsp::timeToCoefficient (v[pReleaseComp], fs);
    const bool limitOn = v[pLimit] > 0.5f;
    limiter.setCeilingDb (v[pLimitLevel]);
    limiter.setRelease (v[pReleaseLimit], fs);
    const double inT = v[pInput], outT = v[pOutput], mixT = v[pMix] * 0.01, thrT = thresholdDb (v[pCompress]);
    const double analogT = v[pAnalog] * 0.01;
    double grMax = 0.0, limMax = 0.0;

    for (int i = 0; i < n; ++i)
    {
        const double inG = kit::lin (smIn.step (inT));
        const double outG = kit::lin (smOut.step (outT));
        const double mix = smMix.step (mixT);
        const double thr = smThr.step (thrT);
        const double analogAmt = smAnalog.step (analogT);

        const double dry[2] = { (double) l[i], (double) r[i] };
        m.inPeak[0] = std::max (m.inPeak[0], std::abs (dry[0]));
        m.inPeak[1] = std::max (m.inPeak[1], std::abs (dry[1]));
        const double x[2] = { dry[0] * inG, dry[1] * inG };

        double det = 0.0;
        for (int c = 0; c < 2; ++c)
            det = std::max (det, std::abs (deEss > 0 ? ch[c].emphasis.process (x[c]) : x[c]));
        env.process (det);
        const double target = kit::grDb (env.levelDb(), thr, ratio, 6.0);
        gr = kit::smoothGr (gr, target, attC, relC);
        grMax = std::max (grMax, gr);
        const double g = std::pow (10.0, -gr * 0.05);

        double y[2];
        for (int c = 0; c < 2; ++c)
        {
            double w = x[c] * g;
            if (analogAmt > 0.0)
                w = ch[c].analog.process (w, 0.0, 3.0 * analogAmt);
            y[c] = w * outG;
        }
        if (limitOn)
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
} // namespace ofx::diodecompressor
