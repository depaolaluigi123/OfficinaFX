#include "StereoWidthProcessor.h"

#include "StereoWidthEditor.h"
#include "StereoWidthIds.h"
#include "StereoWidthPresets.h"
#include "StereoWidthStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::stereowidth
{
using namespace core;

namespace
{
    enum P { pIn, pOut, pMode, pGain, pWidth, pRot, pAsym, pSwap, pInvL, pInvR, pMid, pSide, pShuf, pShufF,
             pTrim, pSpL, pSpM, pSpH, pMix, pMono, pMuteM, pMuteS, kNumP };
    const char* const kIds[kNumP] = { ids::inputFormat, ids::outputFormat, ids::mode, ids::gain, ids::width,
                                      ids::rotation, ids::asymmetry, ids::swapLR, ids::invL, ids::invR,
                                      ids::midGain, ids::sideGain, ids::shuffle, ids::shuffleFreq, ids::bassTrim,
                                      ids::spreadLow, ids::spreadMid, ids::spreadHigh, ids::mix, ids::monoBelow,
                                      ids::midMute, ids::sideMute };
    constexpr double kButterQ8[4] = { 0.50979558, 0.60134489, 0.89997622, 2.56291545 }; // 8th-order Butterworth
    juce::String monoText (float v, int) { return v < 0.5f ? juce::String ("Off") : juce::String ((int) v) + " Hz"; }
    float monoParse (const juce::String& t) { return t.containsIgnoreCase ("off") ? 0.0f : t.getFloatValue(); }
} // namespace

juce::AudioProcessor::BusesProperties StereoWidthProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout StereoWidthProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::inputFormat, "Input format", { "L/R", "M/S" }, kLR));
    l.add (makeChoice (ids::outputFormat, "Output format", { "L/R", "M/S" }, kLR));
    l.add (makeChoice (ids::mode, "Mode", { "Width", "Low width", "Haas spread" }, kModeWidth));
    l.add (makeFloat (ids::gain, "Gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::width, "Width", linearRange (0.0f, 300.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::rotation, "Rotation", linearRange (-45.0f, 45.0f, 0.1f), 0.0f, "deg", 1));
    l.add (makeFloat (ids::asymmetry, "Centre Shift", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeBool (ids::swapLR, "Swap L/R", false));
    l.add (makeBool (ids::invL, "Invert L", false));
    l.add (makeBool (ids::invR, "Invert R", false));
    l.add (makeFloat (ids::midGain, "Mid gain", linearRange (-50.0f, 50.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::sideGain, "Side gain", linearRange (-50.0f, 50.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::midMute, "Mid mute", false));
    l.add (makeBool (ids::sideMute, "Side mute", false));
    l.add (makeFloat (ids::shuffle, "Shuffle", linearRange (0.0f, 300.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::shuffleFreq, "Shuffle frequency", logRange (100.0f, 1000.0f), 400.0f, "Hz", 0));
    l.add (makeFloat (ids::bassTrim, "Bass trim", linearRange (-6.0f, 6.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::spreadLow, "Spread low", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::spreadMid, "Spread mid", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::spreadHigh, "Spread high", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::mix, "Spread mix", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::monoBelow, "Mono below", linearRange (0.0f, 300.0f, 1.0f), 0.0f, "Hz", 0, monoText, monoParse));
    return l;
}

StereoWidthProcessor::StereoWidthProcessor()
    : OfxProcessor (makeBuses(), "StereoWidth", createLayout()),
      presets (apvts, "StereoWidth", makeFactoryPresets())
{
    registerStrings();
    for (int i = 0; i < kNumP; ++i)
        p[i] = apvts.getRawParameterValue (kIds[i]);
}

juce::AudioProcessorEditor* StereoWidthProcessor::createEditor()
{
    return new StereoWidthEditor (*this);
}

int StereoWidthProcessor::popScope (float* l, float* r, int maxN) noexcept
{
    const int w = scopeWrite.load (std::memory_order_acquire);
    if (w - scopeRead > kScope)
        scopeRead = w - kScope;
    int n = 0;
    while (scopeRead < w && n < maxN)
    {
        l[n] = scopeL[(size_t) (scopeRead % kScope)];
        r[n] = scopeR[(size_t) (scopeRead % kScope)];
        ++scopeRead;
        ++n;
    }
    return n;
}

void StereoWidthProcessor::updateFilters (bool force)
{
    const float sf = p[pShufF]->load();
    if (force || sf != lastShufFreq)
    {
        lastShufFreq = sf;
        const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, sf, 0.70710678);
        shufS.setCoeffs (c);
        shufM.setCoeffs (c);
    }
    const float mf = p[pMono]->load();
    if (force || mf != lastMonoFreq)
    {
        lastMonoFreq = mf;
        if (mf >= 0.5f)
            for (int k = 0; k < kHp; ++k)
                monoHp[k].setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, mf, kButterQ8[k]));
    }
}

// Mute goes through the same 10 ms smoothing as the gain, so it does not click.
double StereoWidthProcessor::midTarget() const noexcept
{
    return p[pMuteM]->load() > 0.5f ? 0.0 : dsp::dbToGain (p[pMid]->load());
}

double StereoWidthProcessor::sideTarget() const noexcept
{
    return p[pMuteS]->load() > 0.5f ? 0.0 : dsp::dbToGain (p[pSide]->load());
}

void StereoWidthProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    const double c = 1.0 - std::exp (-1.0 / (0.01 * fs));
    for (auto* s : { &sGain, &sWidth, &sRot, &sAsym, &sMid, &sSide, &sShuf, &sTrim, &sMix, &sLow, &sMidB, &sHigh })
        s->c = c;
    sGain.snap (dsp::dbToGain (p[pGain]->load()));
    sWidth.snap (p[pWidth]->load() * 0.01);
    sRot.snap (p[pRot]->load() * dsp::kPi / 180.0);
    sAsym.snap (p[pAsym]->load() * 0.01);
    sMid.snap (midTarget());
    sSide.snap (sideTarget());
    sShuf.snap (p[pShuf]->load() * 0.01);
    sTrim.snap (dsp::dbToGain (p[pTrim]->load()));
    sMix.snap (p[pMix]->load() * 0.01);
    sLow.snap (p[pSpL]->load() * 0.01);
    sMidB.snap (p[pSpM]->load() * 0.01);
    sHigh.snap (p[pSpH]->load() * 0.01);

    shufS.reset();
    shufM.reset();
    for (auto& f : monoHp)
        f.reset();
    xover.prepare (fs, kBands);
    xover.setFrequency (0, 250.0);
    xover.setFrequency (1, 2500.0);
    const int maxD = (int) (0.031 * fs) + 4;
    for (int b = 0; b < kBands; ++b)
    {
        lines[b].prepare (maxD + 1);
        for (int k = 0; k < kTaps; ++k)
        {
            double ph = (k + 1) * 0.6180339887 + b * 0.3183;
            ph -= std::floor (ph);
            delays[b][k] = juce::jlimit (1, maxD, (int) std::lround (fs * (1.0 + 29.0 * ph) * 0.001));
        }
    }
    correlation.prepare (fs, 300.0);
    eCoeff = std::exp (-1.0 / (0.3 * fs));
    eM = eS = 0.0;
    scopeWrite.store (0);
    scopeRead = 0;
    updateFilters (true);
}

void StereoWidthProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return;
    const int n = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    const bool inMS = (int) p[pIn]->load() == kMS, outMS = (int) p[pOut]->load() == kMS;
    const int mode = (int) p[pMode]->load();
    const bool swap = p[pSwap]->load() > 0.5f, invL = p[pInvL]->load() > 0.5f, invR = p[pInvR]->load() > 0.5f;
    const bool mono = isMonoOn();
    const bool monoLow = p[pMono]->load() >= 0.5f;
    updateFilters (false);
    if (mode != kModeLowWidth && wasLowWidth)
    {
        shufS.reset();
        shufM.reset();
    }
    wasLowWidth = mode == kModeLowWidth;

    sGain.tgt = dsp::dbToGain (p[pGain]->load());
    sWidth.tgt = p[pWidth]->load() * 0.01;
    sRot.tgt = p[pRot]->load() * dsp::kPi / 180.0;
    sAsym.tgt = p[pAsym]->load() * 0.01;
    sMid.tgt = midTarget();
    sSide.tgt = sideTarget();
    sShuf.tgt = p[pShuf]->load() * 0.01;
    sTrim.tgt = dsp::dbToGain (p[pTrim]->load());
    sMix.tgt = mode == kHaasSpread ? p[pMix]->load() * 0.01 : 0.0;
    sLow.tgt = p[pSpL]->load() * 0.01;
    sMidB.tgt = p[pSpM]->load() * 0.01;
    sHigh.tgt = p[pSpH]->load() * 0.01;

    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        double l = std::isfinite (L[i]) ? L[i] : 0.0, r = std::isfinite (R[i]) ? R[i] : 0.0;
        if (inMS)
        {
            const double m0 = l, s0 = r;
            l = m0 + s0;
            r = m0 - s0;
        }
        const double g = sGain.next();
        l *= g;
        r *= g;
        if (invL) l = -l;
        if (invR) r = -r;
        if (swap) std::swap (l, r);

        double m = 0.5 * (l + r), s = 0.5 * (l - r);
        m *= sMid.next();
        s *= sSide.next() * sWidth.next();

        const double shuf = sShuf.next(), trim = sTrim.next();
        if (mode == kModeLowWidth)
        {
            const double sl = shufS.process (s), ml = shufM.process (m);
            s += (shuf - 1.0) * sl;
            m += (trim - 1.0) * ml;
        }

        const double mix = sMix.next();
        const double aL = sLow.next(), aM = sMidB.next(), aH = sHigh.next();
        if (mode == kHaasSpread)
        {
            double bands[kBands];
            xover.process (m, bands);
            const double amt[kBands] = { aL, aM, aH };
            double wet = 0.0;
            for (int b = 0; b < kBands; ++b)
            {
                lines[b].push (bands[b]);
                double acc = 0.0;
                for (int k = 0; k < kTaps; ++k)
                    acc += (k & 1) ? -lines[b].read (delays[b][k]) : lines[b].read (delays[b][k]);
                wet += amt[b] * acc * 0.25;
            }
            s += mix * wet;
        }

        const double a = sAsym.next();
        s += a * m;
        const double norm = 1.0 / (1.0 + std::abs (a));
        m *= norm;
        s *= norm;

        const double th = sRot.next();
        if (th != 0.0)
        {
            const double cs = std::cos (th), sn = std::sin (th);
            const double m2 = m * cs + s * sn;
            s = -m * sn + s * cs;
            m = m2;
        }
        if (monoLow)
            for (auto& f : monoHp)
                s = f.process (s);

        eM = eCoeff * eM + (1.0 - eCoeff) * m * m;
        eS = eCoeff * eS + (1.0 - eCoeff) * s * s;

        double ol = outMS ? m : m + s, orr = outMS ? s : m - s;
        if (mono)
            ol = orr = 0.5 * (ol + orr);
        ol = std::isfinite (ol) ? juce::jlimit (-32.0, 32.0, ol) : 0.0; // safety bound (+30 dBFS)
        orr = std::isfinite (orr) ? juce::jlimit (-32.0, 32.0, orr) : 0.0;
        L[i] = (float) ol;
        R[i] = (float) orr;
        scopeL[(size_t) (w % kScope)] = L[i];
        scopeR[(size_t) (w % kScope)] = R[i];
        ++w;
    }
    scopeWrite.store (w, std::memory_order_release);
    correlation.process (L, R, n);
    correlationOut.store ((float) correlation.get());
    widthOut.store (eM > 1.0e-12 ? (float) juce::jmin (999.0, 100.0 * std::sqrt (eS / eM)) : 0.0f);
}
} // namespace ofx::stereowidth
