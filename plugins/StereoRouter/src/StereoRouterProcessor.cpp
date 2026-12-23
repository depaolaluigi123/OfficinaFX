#include "StereoRouterProcessor.h"

#include "StereoRouterEditor.h"
#include "StereoRouterIds.h"
#include "StereoRouterPresets.h"
#include "StereoRouterStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::stereoRouter
{
using namespace core;

namespace
{
    enum P { pLL, pLR, pRL, pRR, pGain, pInvL, pInvR, kNumP };
    const char* const kIds[kNumP] = { ids::leftToLeft, ids::leftToRight, ids::rightToLeft, ids::rightToRight,
                                      ids::outGain, ids::invertLeft, ids::invertRight };
    constexpr double kLimit = 32.0; // safety bound (+30 dBFS)
} // namespace

juce::AudioProcessor::BusesProperties StereoRouterProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout StereoRouterProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::leftToLeft, "Left to left", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (makeFloat (ids::leftToRight, "Left to right", linearRange (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (makeFloat (ids::rightToLeft, "Right to left", linearRange (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (makeFloat (ids::rightToRight, "Right to right", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::invertLeft, "Invert left", false));
    l.add (makeBool (ids::invertRight, "Invert right", false));
    return l;
}

StereoRouterProcessor::StereoRouterProcessor()
    : OfxProcessor (makeBuses(), "StereoRouter", createLayout()),
      presets (apvts, "StereoRouter", makeFactoryPresets())
{
    registerStrings();
    static_assert (kNumP == kNumParams, "parameter table size");
    for (int i = 0; i < kNumP; ++i)
        p[i] = apvts.getRawParameterValue (kIds[i]);
}

juce::AudioProcessorEditor* StereoRouterProcessor::createEditor()
{
    return new StereoRouterEditor (*this);
}

void StereoRouterProcessor::prepareDsp (double sampleRate, int)
{
    const double c = 1.0 - std::exp (-1.0 / (0.02 * sampleRate));
    for (auto* s : { &sLL, &sLR, &sRL, &sRR, &sGain, &sPolL, &sPolR })
        s->c = c;
    sPolL.snap (p[pInvL]->load() > 0.5f ? -1.0 : 1.0);
    sPolR.snap (p[pInvR]->load() > 0.5f ? -1.0 : 1.0);
    sLL.snap (p[pLL]->load() / 100.0);
    sLR.snap (p[pLR]->load() / 100.0);
    sRL.snap (p[pRL]->load() / 100.0);
    sRR.snap (p[pRR]->load() / 100.0);
    sGain.snap (dsp::dbToGain (p[pGain]->load()));
}

void StereoRouterProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return;
    const int n = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    const bool mono = isMonoOn();

    sLL.tgt = p[pLL]->load() / 100.0;
    sLR.tgt = p[pLR]->load() / 100.0;
    sRL.tgt = p[pRL]->load() / 100.0;
    sRR.tgt = p[pRR]->load() / 100.0;
    sGain.tgt = dsp::dbToGain (p[pGain]->load());
    // polarity glides through zero in 20 ms instead of jumping, so switching does not click
    sPolL.tgt = p[pInvL]->load() > 0.5f ? -1.0 : 1.0;
    sPolR.tgt = p[pInvR]->load() > 0.5f ? -1.0 : 1.0;

    float inPeakL = 0.0f, inPeakR = 0.0f, outPeakL = 0.0f, outPeakR = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        double l = std::isfinite (L[i]) ? (double) L[i] : 0.0;
        double r = std::isfinite (R[i]) ? (double) R[i] : 0.0;
        if (mono)
            l = r = 0.5 * (l + r);
        inPeakL = juce::jmax (inPeakL, (float) std::abs (l));
        inPeakR = juce::jmax (inPeakR, (float) std::abs (r));

        const double ll = sLL.next(), lr = sLR.next(), rl = sRL.next(), rr = sRR.next(), g = sGain.next();
        double ol = (l * ll + r * rl) * g;
        double orr = (l * lr + r * rr) * g;
        if (mono) // the matrix may be asymmetric: the output stays centred
            ol = orr = 0.5 * (ol + orr);
        ol *= sPolL.next();
        orr *= sPolR.next();
        ol = std::isfinite (ol) ? juce::jlimit (-kLimit, kLimit, ol) : 0.0;
        orr = std::isfinite (orr) ? juce::jlimit (-kLimit, kLimit, orr) : 0.0;
        L[i] = (float) ol;
        R[i] = (float) orr;
        outPeakL = juce::jmax (outPeakL, std::abs (L[i]));
        outPeakR = juce::jmax (outPeakR, std::abs (R[i]));
    }
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (inPeakL));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (inPeakR));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (outPeakL));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (outPeakR));
}
} // namespace ofx::stereoRouter
