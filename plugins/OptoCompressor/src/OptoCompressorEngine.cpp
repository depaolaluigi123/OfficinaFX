#include "OptoCompressorEngine.h"

namespace ofx::optocompressor
{
void Engine::prepare (double sampleRate, int)
{
    fs = sampleRate;
    for (auto& c : ch)
    {
        c.rms.setTime (5.0, fs);
        c.analog.prepare (fs);
    }
    memC = dsp::timeToCoefficient (1000.0, fs);
    chargeC = dsp::timeToCoefficient (350.0, fs);
    fastRelC = dsp::timeToCoefficient (60.0, fs);
    for (auto* s : { &smGain, &smMix, &smOut, &smHf })
        s->setTime (10.0, fs);
    lastHf = -1.0;
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
    {
        c.hfShelf.reset();
        c.lowShelf.reset();
        c.rms.reset();
        c.analog.reset();
    }
    fast = slow = memory = gr = 0.0;
    for (auto* s : { &smGain, &smMix, &smOut, &smHf })
        s->reset();
}

void Engine::process (const float* v, float* l, float* r, int n, double, BlockMeters& m)
{
    const bool limit = (int) v[pMode] == kLimit;
    const bool cellA = (int) v[pCell] == kCellA;
    const double prGain = v[pPeakReduction] * 0.4; // sidechain gain 0..+40 dB
    const double ratio = limit ? 100.0 : 3.0;
    const double knee = limit ? 3.0 : 10.0;
    const double analogAmt = v[pAnalog] * 0.01;
    const double thr = -20.0;
    const double gainT = v[pGain], outT = v[pOutGain], mixT = v[pMix] * 0.01, hfT = v[pHf];

    double grMax = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double hf = smHf.step (hfT * 0.01);
        if (std::abs (hf - lastHf) > 0.002)
        {
            lastHf = hf;
            const auto hs = dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 2000.0, 0.6, 10.0 * hf);
            const auto ls = dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 200.0, 0.6, -6.0 * hf);
            for (auto& c : ch)
            {
                c.hfShelf.setCoeffs (hs);
                c.lowShelf.setCoeffs (ls);
            }
        }
        const double mk = kit::lin (smGain.step (gainT));
        const double outG = kit::lin (smOut.step (outT));
        const double mix = smMix.step (mixT);

        const double dry[2] = { (double) l[i], (double) r[i] };
        m.inPeak[0] = std::max (m.inPeak[0], std::abs (dry[0]));
        m.inPeak[1] = std::max (m.inPeak[1], std::abs (dry[1]));

        double level = -200.0;
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            s.rms.process (s.lowShelf.process (s.hfShelf.process (dry[c])));
            level = std::max (level, s.rms.levelDb());
        }
        const double target = kit::grDb (level + prGain, thr, ratio, knee);
        memory = dsp::flushTiny (memC * memory + (1.0 - memC) * target);
        const double depth = std::clamp (memory / 15.0, 0.0, 1.0);

        if (cellA)
        {
            const double slowTarget = 0.5 * target;
            if (slowTarget > slow)
                slow = chargeC * slow + (1.0 - chargeC) * slowTarget;
            else
            {
                const double c = dsp::timeToCoefficient (1000.0 + 4000.0 * depth, fs);
                slow = dsp::flushTiny (c * slow + (1.0 - c) * slowTarget);
            }
            const double fastTarget = std::max (0.0, target - slow);
            if (fastTarget > fast)
            {
                const double c = dsp::timeToCoefficient (10.0 / (1.0 + (fastTarget - fast) / 10.0), fs);
                fast = c * fast + (1.0 - c) * fastTarget;
            }
            else
                fast = dsp::flushTiny (fastRelC * fast + (1.0 - fastRelC) * fastTarget);
            gr = fast + slow;
        }
        else
        {
            if (target > gr)
            {
                const double c = dsp::timeToCoefficient (6.0 / (1.0 + (target - gr) / 10.0), fs);
                gr = c * gr + (1.0 - c) * target;
            }
            else
            {
                const double c = dsp::timeToCoefficient (300.0 + 1200.0 * depth, fs);
                gr = dsp::flushTiny (c * gr + (1.0 - c) * target);
            }
        }
        grMax = std::max (grMax, gr);
        const double g = std::pow (10.0, -gr * 0.05);

        double out[2];
        for (int c = 0; c < 2; ++c)
        {
            double y = dry[c] * g * mk;
            if (analogAmt > 0.0)
                y = ch[c].analog.process (y, 0.04 * analogAmt, 2.5 * analogAmt) + ch[c].analog.hiss (analogAmt, gr);
            out[c] = kit::guard ((dry[c] * (1.0 - mix) + y * mix) * outG);
            m.outPeak[c] = std::max (m.outPeak[c], std::abs (out[c]));
        }
        l[i] = (float) out[0];
        r[i] = (float) out[1];
    }
    m.gr[0] = grMax;
}
} // namespace ofx::optocompressor
