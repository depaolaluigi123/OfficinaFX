#include "PseudoStereoProcessor.h"

#include "PseudoStereoEditor.h"
#include "PseudoStereoIds.h"
#include "PseudoStereoPresets.h"
#include "PseudoStereoStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::pseudostereo
{
using namespace core;

namespace
{
    enum P { pMode, pSpread, pDensity, pFc, pSweeps, pLf, pShape, pDelay, pXFeed, pWidth, pRot, pInvL, pInvR, pSwap,
             pIn, pTweak, kNumP };
    const char* const kIds[kNumP] = { ids::mode, ids::spread, ids::density, ids::centerFreq, ids::sweeps, ids::lfSpread,
                                      ids::shape, ids::delay, ids::xFeed, ids::width, ids::rotation, ids::invL,
                                      ids::invR, ids::swapLR, ids::inGain, ids::tweak };
    constexpr double kDecay = 0.85;      // finger weights are (-kDecay)^n
    constexpr double kSweepHz = 0.25;    // comb sweep LFO rate
} // namespace

juce::AudioProcessor::BusesProperties PseudoStereoProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PseudoStereoProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Comb", "Band split", "Comb + band split" }, kComb));
    l.add (makeFloat (ids::spread, "Spread", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::density, "Density", linearRange (2.0f, 16.0f, 1.0f), 6.0f, "", 0));
    l.add (makeFloat (ids::centerFreq, "Comb Start", logRange (100.0f, 2000.0f), 500.0f, "Hz", 0));
    l.add (makeFloat (ids::sweeps, "Comb Motion", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::lfSpread, "Low-frequency spread", linearRange (0.0f, 100.0f, 1.0f), 30.0f, "%", 0));
    l.add (makeFloat (ids::shape, "Shape", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::delay, "Delay", linearRange (0.0f, 30.0f, 0.1f), 8.0f, "ms", 1));
    l.add (makeFloat (ids::xFeed, "Cross-feed", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::width, "Width", linearRange (0.0f, 200.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::rotation, "Rotation", linearRange (-45.0f, 45.0f, 0.1f), 0.0f, "deg", 1));
    l.add (makeBool (ids::invL, "Invert L", false));
    l.add (makeBool (ids::invR, "Invert R", false));
    l.add (makeBool (ids::swapLR, "Swap L/R", false));
    l.add (makeFloat (ids::inGain, "Input gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::tweak, "Comb Offset", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    return l;
}

PseudoStereoProcessor::PseudoStereoProcessor()
    : OfxProcessor (makeBuses(), "PseudoStereo", createLayout()),
      presets (apvts, "PseudoStereo", makeFactoryPresets())
{
    registerStrings();
    for (int i = 0; i < kNumP; ++i)
        p[i] = apvts.getRawParameterValue (kIds[i]);
}

juce::AudioProcessorEditor* PseudoStereoProcessor::createEditor()
{
    return new PseudoStereoEditor (*this);
}

void PseudoStereoProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    const double c = 1.0 - std::exp (-1.0 / (0.01 * fs));
    for (auto* s : { &sSpread, &sWidth, &sRot, &sInGain, &sLf, &sShape, &sXFeed })
        s->c = c;
    sD.c = 1.0 - std::exp (-1.0 / (0.03 * fs));
    sSpread.snap (p[pSpread]->load() * 0.01);
    sWidth.snap (p[pWidth]->load() * 0.01);
    sRot.snap (p[pRot]->load() * dsp::kPi / 180.0);
    sInGain.snap (dsp::dbToGain (p[pIn]->load()));
    sLf.snap (p[pLf]->load() * 0.01);
    sShape.snap (p[pShape]->load() * 0.01);
    sXFeed.snap (p[pXFeed]->load() * 0.01);
    const double ratio = std::pow (2.0, (p[pTweak]->load() - 50.0) / 50.0 * 0.25);
    sD.snap (0.5 * fs / (p[pFc]->load() * ratio));

    int size = 1;
    while (size < (int) (0.3 * fs)) size <<= 1;
    ring.assign ((size_t) size, 0.0);
    ringMask = size - 1;
    ringPos = 0;
    lfoPhase = 0.0;
    split.prepare (fs, 2);
    crossDelay.prepare ((int) (0.031 * fs) + 2);
    lpA.reset();
    hpA.reset();
    lowS.reset();
    lowS.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, 300.0, 0.70710678));
    lastFc = -1.0f;
    lastDelay = -1.0f;
    correlation.prepare (fs, 300.0);
}

void PseudoStereoProcessor::onHostReset() noexcept
{
    sSpread.snap (p[pSpread]->load() * 0.01);
    sWidth.snap (p[pWidth]->load() * 0.01);
    sRot.snap (p[pRot]->load() * dsp::kPi / 180.0);
    sInGain.snap (dsp::dbToGain (p[pIn]->load()));
    sLf.snap (p[pLf]->load() * 0.01);
    sShape.snap (p[pShape]->load() * 0.01);
    sXFeed.snap (p[pXFeed]->load() * 0.01);
    const double ratio = std::pow (2.0, (p[pTweak]->load() - 50.0) / 50.0 * 0.25);
    sD.snap (0.5 * fs / (p[pFc]->load() * ratio));

    std::fill (ring.begin(), ring.end(), 0.0);
    ringPos = 0;
    split.reset();
    crossDelay.reset();
    lpA.reset();
    hpA.reset();
    lowS.reset();
    correlation.reset();
}

void PseudoStereoProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return;
    const int n = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    const int mode = (int) p[pMode]->load();
    const int fingers = juce::jlimit (2, kMaxFingers, (int) std::lround (p[pDensity]->load()));
    const float fc = p[pFc]->load();
    if (fc != lastFc)
    {
        lastFc = fc;
        split.setFrequency (0, fc);
        const double fcc = juce::jmin ((double) fc, 0.45 * fs);
        lpA.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, fcc, 0.70710678));
        hpA.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, fcc, 0.70710678));
    }
    const float dl = p[pDelay]->load();
    if (dl != lastDelay)
    {
        lastDelay = dl;
        crossDelay.setDelay ((int) std::lround (dl * 0.001 * fs));
    }
    double norm = 0.0, w = 1.0;
    for (int k = 0; k < fingers; ++k, w *= kDecay * kDecay)
        norm += w;
    norm = 1.0 / std::sqrt (norm); // equal power for a white input

    const double ratio = std::pow (2.0, (p[pTweak]->load() - 50.0) / 50.0 * 0.25);
    const double baseD = 0.5 * fs / ((double) fc * ratio);
    const double depthOct = p[pSweeps]->load() * 0.01 * 0.3;
    const double lfoInc = kSweepHz / fs;
    const double maxD = (double) ringMask / (double) fingers - 2.0;

    sSpread.tgt = p[pSpread]->load() * 0.01;
    sWidth.tgt = p[pWidth]->load() * 0.01;
    sRot.tgt = p[pRot]->load() * dsp::kPi / 180.0;
    sInGain.tgt = dsp::dbToGain (p[pIn]->load());
    sLf.tgt = p[pLf]->load() * 0.01;
    sShape.tgt = p[pShape]->load() * 0.01;
    sXFeed.tgt = p[pXFeed]->load() * 0.01;

    const bool invL = p[pInvL]->load() > 0.5f, invR = p[pInvR]->load() > 0.5f, swap = p[pSwap]->load() > 0.5f;
    const bool mono = isMonoOn();

    for (int i = 0; i < n; ++i)
    {
        const double l0 = std::isfinite (L[i]) ? L[i] : 0.0, r0 = std::isfinite (R[i]) ? R[i] : 0.0;
        const double x = 0.5 * (l0 + r0) * sInGain.next();

        ringPos = (ringPos + 1) & ringMask;
        ring[(size_t) ringPos] = x;
        lfoPhase += lfoInc;
        if (lfoPhase >= 1.0) lfoPhase -= 1.0;
        sD.tgt = baseD * std::pow (2.0, depthOct * std::sin (2.0 * dsp::kPi * lfoPhase));
        const double D = juce::jlimit (2.0, maxD, sD.next());

        auto comb = [&]() {
            double acc = 0.0, wt = 1.0;
            for (int k = 0; k < fingers; ++k, wt *= -kDecay)
            {
                const double d = D * k;
                const int di = (int) d;
                const double fr = d - di;
                const double a = ring[(size_t) ((ringPos - di) & ringMask)];
                const double b = ring[(size_t) ((ringPos - di - 1) & ringMask)];
                acc += wt * (a + fr * (b - a));
            }
            return acc * norm;
        };

        double s = 0.0;
        const double shape = sShape.next(), xf = sXFeed.next();
        if (mode == kComb)
            s = comb();
        else
        {
            double bands[2];
            split.process (x, bands);
            const double lo2 = lpA.process (x), hi2 = hpA.process (x);
            const double loB = (1.0 - shape) * bands[0] + shape * lo2;
            const double hiB = (1.0 - shape) * bands[1] + shape * hi2;
            const double hiD = crossDelay.process (hiB); // Cross-split: the highs arrive `delay` later
            s = loB - (mode == kCombBandSplit ? hiD : hiB);
            if (mode == kCombBandSplit)
                s += xf * comb();
        }
        s *= sSpread.next();
        s -= sLf.next() * lowS.process (s);
        s *= sWidth.next();

        double m = x;
        const double th = sRot.next();
        if (th != 0.0)
        {
            const double cs = std::cos (th), sn = std::sin (th);
            const double m2 = m * cs + s * sn;
            s = -m * sn + s * cs;
            m = m2;
        }
        double ol = m + s, orr = m - s;
        if (invL) ol = -ol;
        if (invR) orr = -orr;
        if (swap) std::swap (ol, orr);
        if (mono)
            ol = orr = 0.5 * (ol + orr);
        ol = std::isfinite (ol) ? juce::jlimit (-32.0, 32.0, ol) : 0.0;
        orr = std::isfinite (orr) ? juce::jlimit (-32.0, 32.0, orr) : 0.0;
        L[i] = (float) ol;
        R[i] = (float) orr;
    }
    correlation.process (L, R, n);
    correlationOut.store ((float) correlation.get());
}
} // namespace ofx::pseudostereo
