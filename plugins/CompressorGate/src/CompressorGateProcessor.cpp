#include "CompressorGateProcessor.h"

#include "CompressorGateEditor.h"
#include "CompressorGateIds.h"
#include "CompressorGatePresets.h"
#include "CompressorGateStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::compressorgate
{
using namespace core;

namespace
{
    juce::String formatRatio (float v)
    {
        if (v >= 49.95f)
            return juce::String::fromUTF8 ("\xe2\x88\x9e");
        return juce::String (v, v < 10.0f ? 2 : 1) + ":1";
    }

    float parseRatio (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        if (s.contains ("inf") || s.contains (juce::String::fromUTF8 ("\xe2\x88\x9e")))
            return 50.0f;
        return s.getFloatValue();
    }

} // namespace

juce::AudioProcessor::BusesProperties CompressorGateProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
}

juce::AudioProcessorValueTreeState::ParameterLayout CompressorGateProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;

    layout.add (makeFloat (i::inGainL, "Input L", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (i::inGainR, "Input R", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));

    layout.add (makeBool (i::compOn, "Compressor", true));
    layout.add (makeFloat (i::threshold, "Threshold", linearRange (-80.0f, 0.0f, 0.1f), -18.0f, "dB", 1));
    layout.add (makeFloat (i::ratio, "Ratio", logRange (0.5f, 50.0f), 3.0f, {}, 2,
                           [] (float v, int) { return formatRatio (v); }, parseRatio));
    layout.add (makeFloat (i::knee, "Knee", linearRange (0.0f, 24.0f, 0.1f), 6.0f, "dB", 1));
    layout.add (makeFloat (i::attack, "Attack", logRange (0.05f, 500.0f), 5.0f, {}, 2,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeFloat (i::release, "Release", logRange (5.0f, 5000.0f), 120.0f, {}, 1,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeFloat (i::autoRelease, "Auto Release", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    layout.add (makeFloat (i::makeup, "Makeup", linearRange (-24.0f, 36.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeBool (i::autoMakeup, "Auto Makeup", false));

    layout.add (makeBool (i::gateOn, "Gate", false));
    layout.add (makeChoice (i::gateMode, "Gate Mode", { "Gate", "Expander" }, 0));
    layout.add (makeFloat (i::gateOpen, "Open", linearRange (-90.0f, 0.0f, 0.1f), -50.0f, "dB", 1));
    layout.add (makeFloat (i::gateClose, "Close", linearRange (-90.0f, 0.0f, 0.1f), -56.0f, "dB", 1));
    layout.add (makeFloat (i::gateRange, "Range", linearRange (-90.0f, 0.0f, 0.1f), -40.0f, "dB", 1));
    layout.add (makeFloat (i::expRatio, "Exp Ratio", linearRange (1.0f, 10.0f, 0.01f), 2.0f, {}, 2,
                           [] (float v, int) { return juce::String (v, 2) + ":1"; }));
    layout.add (makeFloat (i::gateAttack, "Gate Attack", logRange (0.05f, 100.0f), 1.0f, {}, 2,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeFloat (i::gateHold, "Hold", linearRange (0.0f, 2000.0f, 1.0f), 20.0f, {}, 0,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeFloat (i::gateRelease, "Gate Release", logRange (5.0f, 5000.0f), 150.0f, {}, 1,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));

    layout.add (makeChoice (i::filterMode, "SC Filter", { "Wideband", "Sidechain", "Split" }, kWideband));
    layout.add (makeChoice (i::filterType, "Filter Type", { "Low-pass", "High-pass", "Band-pass", "Notch" }, kHighPass));
    layout.add (makeFloat (i::filterFreq, "Freq", logRange (20.0f, 20000.0f), 1000.0f, {}, 0,
                           [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    layout.add (makeFloat (i::filterQ, "Q", logRange (0.2f, 10.0f), 0.707f, {}, 2));
    layout.add (makeBool (i::listen, "Listen", false));
    layout.add (makeChoice (i::scSource, "SC Source", { "Internal", "External" }, 0));
    layout.add (makeChoice (i::keyMode, "Key", { "Linked", "Left", "Right", "Dual" }, kLinked));
    layout.add (makeBool (i::lookahead, "Lookahead", false));
    layout.add (makeChoice (i::detector, "Detector", { "Peak", "RMS" }, kPeak));

    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return layout;
}

CompressorGateProcessor::CompressorGateProcessor()
    : OfxProcessor (makeBuses(), "CompressorGate", createLayout()),
      presets (apvts, "CompressorGate", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw = { get (i::inGainL), get (i::inGainR), get (i::compOn), get (i::threshold), get (i::ratio), get (i::knee),
            get (i::attack), get (i::release), get (i::autoRelease), get (i::makeup), get (i::autoMakeup),
            get (i::gateOn), get (i::gateMode), get (i::gateOpen), get (i::gateClose), get (i::gateRange),
            get (i::expRatio), get (i::gateAttack), get (i::gateHold), get (i::gateRelease), get (i::filterMode),
            get (i::filterType), get (i::filterFreq), get (i::filterQ), get (i::listen), get (i::scSource),
            get (i::keyMode), get (i::lookahead), get (i::detector), get (i::mix), get (i::outGain), get (i::mono) };

    apvts.addParameterListener (ids::lookahead, this);
}

CompressorGateProcessor::~CompressorGateProcessor()
{
    apvts.removeParameterListener (ids::lookahead, this);
}

juce::AudioProcessorEditor* CompressorGateProcessor::createEditor()
{
    return new CompressorGateEditor (*this);
}

int CompressorGateProcessor::computeLatency() const noexcept
{
    return raw.lookahead->load() > 0.5f ? Engine::lookaheadSamples (currentSampleRate) : 0;
}

void CompressorGateProcessor::parameterChanged (const juce::String&, float)
{
    setLatencySamples (computeLatency());
}

void CompressorGateProcessor::prepareDsp (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (computeLatency());
}

void CompressorGateProcessor::onHostReset() noexcept
{
    // filters, lookahead delays, detectors, comp/gate gain states
    engine.reset();
}

Params CompressorGateProcessor::readParams() const noexcept
{
    Params p;
    p.inGainL = raw.inGainL->load();
    p.inGainR = raw.inGainR->load();
    p.compOn = raw.compOn->load() > 0.5f;
    p.threshold = raw.threshold->load();
    p.ratio = raw.ratio->load();
    p.knee = raw.knee->load();
    p.attack = raw.attack->load();
    p.release = raw.release->load();
    p.autoRelease = raw.autoRelease->load();
    p.makeup = raw.makeup->load();
    p.autoMakeup = raw.autoMakeup->load() > 0.5f;
    p.gateOn = raw.gateOn->load() > 0.5f;
    p.gateMode = (int) raw.gateMode->load();
    p.gateOpen = raw.gateOpen->load();
    p.gateClose = raw.gateClose->load();
    p.gateRange = raw.gateRange->load();
    p.expRatio = raw.expRatio->load();
    p.gateAttack = raw.gateAttack->load();
    p.gateHold = raw.gateHold->load();
    p.gateRelease = raw.gateRelease->load();
    p.filterMode = (int) raw.filterMode->load();
    p.filterType = (int) raw.filterType->load();
    p.filterFreq = raw.filterFreq->load();
    p.filterQ = raw.filterQ->load();
    p.listen = raw.listen->load() > 0.5f;
    p.externalSidechain = (int) raw.scSource->load() == 1;
    p.keyMode = (int) raw.keyMode->load();
    p.lookahead = raw.lookahead->load() > 0.5f;
    p.detector = (int) raw.detector->load();
    p.mix = raw.mix->load();
    p.outGain = raw.outGain->load();
    p.mono = raw.mono->load() > 0.5f;
    return p;
}

void CompressorGateProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const Params p = readParams();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    const float *scL = nullptr, *scR = nullptr;
    if (isSidechainActive() && buffer.getNumChannels() >= 4)
    {
        scL = buffer.getReadPointer (2);
        scR = buffer.getReadPointer (3);
    }

    BlockMeters m;
    engine.process (p, left, right, scL, scR, n, m);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
    meters.holdMax (kMeterCompReduction, (float) m.compReductionDb);
    meters.holdMax (kMeterGateReduction, (float) m.gateReductionDb);
    meters.set (kMeterGateOpen, m.gateOpen ? 1.0f : 0.0f);
    meters.set (kMeterDetector, (float) m.detectorDb);
}
} // namespace ofx::compressorgate


