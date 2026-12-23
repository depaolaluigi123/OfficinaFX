#include "FETCompressorEngine.h"

namespace ofx::fetcompressor
{
double Engine::attackMicros (double s) noexcept
{
    return 800.0 * std::pow (20.0 / 800.0, (std::clamp (s, 1.0, 7.0) - 1.0) / 6.0);
}

double Engine::releaseMillis (double s) noexcept
{
    return 1100.0 * std::pow (50.0 / 1100.0, (std::clamp (s, 1.0, 7.0) - 1.0) / 6.0);
}

void Engine::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    maxBlock = std::max (1, maxBlockSize);
    os.prepare (2, maxBlock, 2, dsp::Oversampler::Filter::LinearPhaseFir, true);
    latency = os.getLatencySamples();
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].prepare (latency + 2);
        dryDelay[c].setDelay (latency);
        dryBuf[c].assign ((size_t) maxBlock, 0.0f);
        dc[c].prepare (fs * 2.0);
        analog[c].prepare (fs);
    }
    env.setRelease (3.0, fs);
    memory.prepare (fs, 300.0);
    for (auto* s : { &smIn, &smOut, &smMix })
        s->setTime (10.0, fs);
    reset();
}

void Engine::reset()
{
    os.reset();
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].reset();
        dc[c].reset();
        analog[c].reset();
    }
    env.reset();
    memory.reset();
    for (auto* s : { &smIn, &smOut, &smMix })
        s->reset();
    gr = 0.0;
}

void Engine::process (const float* v, float* l, float* r, int n, double, BlockMeters& m)
{
    for (int off = 0; off < n; off += maxBlock)
        processChunk (v, l + off, r + off, std::min (maxBlock, n - off), m);
}

void Engine::processChunk (const float* v, float* l, float* r, int n, BlockMeters& m)
{
    static constexpr double kRatios[] = { 4.0, 8.0, 12.0, 20.0, 25.0 };
    const int ratioIdx = std::clamp ((int) v[pRatio], 0, 4);
    const bool all = ratioIdx == kAll;
    const bool compOff = v[pCompOff] > 0.5f;
    const bool dirty = (int) v[pRevision] == kDirty;
    const double analogAmt = v[pAnalog] * 0.01;
    const double attMs = attackMicros (v[pAttack]) * 0.001;
    const double relBase = releaseMillis (v[pRelease]) * (dirty ? 0.8 : 1.0);
    const double attC = dsp::timeToCoefficient (attMs, fs);
    const double inT = v[pInput] <= -59.9f ? 0.0 : kit::lin (v[pInput]);
    const double outT = v[pOutput] <= -59.9f ? 0.0 : kit::lin (v[pOutput]);
    const double mixT = v[pMix] * 0.01;
    const double thr = -10.0;

    // saturation settings
    const double satAmt = std::min (1.5, analogAmt + (dirty ? 0.5 * std::max (analogAmt, 0.2) : 0.0));
    const double extra = all ? 0.35 : 0.0;
    const bool satOn = satAmt + extra > 0.0;
    const double drive = 1.0 + (dirty ? 3.2 : 2.2) * satAmt + 2.0 * extra;
    const double bias = (dirty ? 0.06 : 0.14) * std::min (1.0, satAmt + extra);
    const double tb = std::tanh (bias);
    const double norm = 1.0 / (drive * (1.0 - tb * tb));

    double grMax = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double inG = smIn.step (inT);
        const double dry[2] = { (double) l[i], (double) r[i] };
        m.inPeak[0] = std::max (m.inPeak[0], std::abs (dry[0]));
        m.inPeak[1] = std::max (m.inPeak[1], std::abs (dry[1]));
        for (int c = 0; c < 2; ++c)
            dryBuf[c][(size_t) i] = (float) dryDelay[c].process (dry[c]);

        const double x0 = dry[0] * inG, x1 = dry[1] * inG;
        env.process (std::max (std::abs (x0), std::abs (x1)));
        double target = 0.0;
        if (! compOff)
        {
            target = kit::grDb (env.levelDb(), thr, all ? 100.0 : kRatios[ratioIdx], 2.0);
            if (all)
                target *= 1.06; // over-compression: the curve keeps falling past the threshold
        }
        const double avg = memory.update (gr);
        const double relC = dsp::timeToCoefficient (relBase * (0.4 + 0.6 * std::min (1.0, avg / 8.0)), fs);
        gr = kit::smoothGr (gr, target, attC, relC);
        grMax = std::max (grMax, gr);
        const double g = std::pow (10.0, -gr * 0.05);
        l[i] = (float) (x0 * g);
        r[i] = (float) (x1 * g);
    }

    // saturation stage at 2x the sample rate
    float* chans[2] = { l, r };
    juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
    auto up = os.upsample (block);
    if (satOn)
        for (int c = 0; c < 2; ++c)
        {
            float* p = up.getChannelPointer ((size_t) c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                const double x = std::clamp ((double) p[i], -8.0, 8.0);
                const double y = (std::tanh (drive * x + bias) - tb) * norm;
                p[i] = (float) dc[c].process (y);
            }
        }
    os.downsample (block);

    for (int i = 0; i < n; ++i)
    {
        const double outG = smOut.step (outT);
        const double mix = smMix.step (mixT);
        const double wet[2] = { (double) l[i], (double) r[i] };
        double o[2];
        for (int c = 0; c < 2; ++c)
        {
            double w = wet[c] * outG;
            if (analogAmt > 0.0)
                w += analog[c].hiss (analogAmt, gr);
            o[c] = kit::guard ((double) dryBuf[c][(size_t) i] * (1.0 - mix) + w * mix);
            m.outPeak[c] = std::max (m.outPeak[c], std::abs (o[c]));
        }
        l[i] = (float) o[0];
        r[i] = (float) o[1];
    }
    m.gr[0] = std::max (m.gr[0], grMax);
}
} // namespace ofx::fetcompressor
