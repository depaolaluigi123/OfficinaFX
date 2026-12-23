#include "TubeCompEngine.h"

namespace ofx::tubecomp
{
const TimeConstant& Engine::timeConstant (int index) noexcept
{
    static const TimeConstant table[6] = {
        { 0.2, 1, { 1.0, 0.0, 0.0 }, { 300.0, 0.0, 0.0 } },
        { 0.2, 1, { 1.0, 0.0, 0.0 }, { 800.0, 0.0, 0.0 } },
        { 0.4, 1, { 1.0, 0.0, 0.0 }, { 2000.0, 0.0, 0.0 } },
        { 0.4, 2, { 0.6, 0.4, 0.0 }, { 500.0, 5000.0, 0.0 } },
        { 0.8, 2, { 0.55, 0.45, 0.0 }, { 2000.0, 10000.0, 0.0 } },
        { 0.8, 3, { 0.4, 0.3, 0.3 }, { 300.0, 4000.0, 25000.0 } },
    };
    return table[std::clamp (index, 1, 6) - 1];
}

double Engine::gainReduction (double d, double knee) noexcept
{
    double e;
    if (d <= -0.5 * knee)
        return 0.0;
    if (d >= 0.5 * knee)
        e = d;
    else
        e = (d + 0.5 * knee) * (d + 0.5 * knee) / (2.0 * knee);
    return e * e / (3.0 + e); // = e * (1 - 1 / r) with r = 1 + e / 3
}

void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    for (auto& c : ch)
    {
        c.peak.setRelease (8.0, fs);
        c.analog.prepare (fs);
    }
    for (auto* s : { &smIn[0], &smIn[1], &smOut[0], &smOut[1], &smMix, &smDrive })
        s->setTime (10.0, fs);
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
    {
        c.peak.reset();
        c.analog.reset();
        c.g[0] = c.g[1] = c.g[2] = 0.0;
    }
    for (auto* s : { &smIn[0], &smIn[1], &smOut[0], &smOut[1], &smMix, &smDrive })
        s->reset();
}

void Engine::process (const float* v, float* l, float* r, int n, double, BlockMeters& m)
{
    const int link = (int) v[pLink];
    const bool glue = (int) v[pCharacter] == kGlue;
    const double kneeDb = glue ? 16.0 : 10.0;
    // parameter set used by each processing channel: in Linked mode both use the "L" controls
    const int idx[2] = { 0, link == kLinked ? 0 : 1 };
    const double inT[2] = { v[pInputL], v[pInputR] };
    const double outT[2] = { v[pOutputL], v[pOutputR] };
    const double thr[2] = { thresholdDb (v[pThresholdL]), thresholdDb (v[pThresholdR]) };
    const TimeConstant* tc[2] = { &timeConstant ((int) std::lround (v[pTimeL])), &timeConstant ((int) std::lround (v[pTimeR])) };
    double attC[2], relC[2][3];
    for (int c = 0; c < 2; ++c)
    {
        const auto& t = *tc[idx[c]];
        attC[c] = dsp::timeToCoefficient (t.attackMs, fs);
        for (int k = 0; k < t.stages; ++k)
            relC[c][k] = dsp::timeToCoefficient (t.releaseMs[k], fs);
    }
    const double mixT = v[pMix] * 0.01, driveT = v[pDrive] * 0.01;
    double grMax[2] = { 0.0, 0.0 };

    for (int i = 0; i < n; ++i)
    {
        const double drive = smDrive.step (driveT);
        const double mix = smMix.step (mixT);
        const double dry[2] = { (double) l[i], (double) r[i] };
        m.inPeak[0] = std::max (m.inPeak[0], std::abs (dry[0]));
        m.inPeak[1] = std::max (m.inPeak[1], std::abs (dry[1]));
        double a[2] = { dry[0], dry[1] };
        if (link == kMidSide)
        {
            a[0] = 0.5 * (dry[0] + dry[1]);
            a[1] = 0.5 * (dry[0] - dry[1]);
        }

        double x[2], level[2];
        for (int c = 0; c < 2; ++c)
        {
            x[c] = a[c] * kit::lin (smIn[c].step (inT[idx[c]]));
            ch[c].peak.process (x[c]);
            level[c] = ch[c].peak.levelDb();
        }
        if (link == kLinked)
            level[0] = level[1] = std::max (level[0], level[1]);

        double y[2];
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            const auto& t = *tc[idx[c]];
            const double target = gainReduction (level[c] - thr[idx[c]], kneeDb);
            double total = 0.0;
            for (int k = 0; k < t.stages; ++k)
            {
                const double tk = t.share[k] * target;
                s.g[k] = kit::smoothGr (s.g[k], tk, attC[c], relC[c][k]);
                total += s.g[k];
            }
            grMax[c] = std::max (grMax[c], total);
            double w = x[c] * std::pow (10.0, -total * 0.05);
            const double even = 0.05 * drive + (glue ? 0.006 * total : 0.0);
            const double odd = 2.5 * drive + (glue ? 0.04 * total : 0.0);
            if (even > 0.0 || odd > 0.0)
                w = s.analog.process (w, even, odd);
            y[c] = w * kit::lin (smOut[c].step (outT[idx[c]]));
        }
        if (link == kMidSide)
        {
            const double w0 = y[0] + y[1], w1 = y[0] - y[1];
            y[0] = w0;
            y[1] = w1;
        }
        const double o0 = kit::guard (dry[0] * (1.0 - mix) + y[0] * mix);
        const double o1 = kit::guard (dry[1] * (1.0 - mix) + y[1] * mix);
        l[i] = (float) o0;
        r[i] = (float) o1;
        m.outPeak[0] = std::max (m.outPeak[0], std::abs (o0));
        m.outPeak[1] = std::max (m.outPeak[1], std::abs (o1));
    }
    m.gr[0] = grMax[0];
    m.gr[1] = grMax[1];
}
} // namespace ofx::tubecomp
