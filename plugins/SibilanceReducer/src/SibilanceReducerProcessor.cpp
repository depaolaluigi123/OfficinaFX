#include "SibilanceReducerProcessor.h"

#include "SibilanceReducerEditor.h"
#include "SibilanceReducerIds.h"
#include "SibilanceReducerPresets.h"
#include "SibilanceReducerStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::sibilancereducer
{
using namespace core;

juce::AudioProcessor::BusesProperties SibilanceReducerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout SibilanceReducerProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    const auto freq = [] (float v, int) { return formatFrequency (v); };

    layout.add (makeFloat (i::detLow, "Detect Low", logRange (1000.0f, 16000.0f), 4000.0f, {}, 0, freq, parseFrequency));
    layout.add (makeFloat (i::detHigh, "Detect High", logRange (1000.0f, 16000.0f), 10000.0f, {}, 0, freq, parseFrequency));
    layout.add (makeFloat (i::suppLow, "Suppress Low", logRange (1000.0f, 16000.0f), 4000.0f, {}, 0, freq, parseFrequency));
    layout.add (makeFloat (i::suppHigh, "Suppress High", logRange (1000.0f, 16000.0f), 10000.0f, {}, 0, freq, parseFrequency));
    layout.add (makeBool (i::linkBands, "Link Bands", true));
    layout.add (makeChoice (i::mode, "Mode", { "Split", "Wide" }, kSplit));
    layout.add (makeChoice (i::filterShape, "Filter Shape", { "Band", "High-shelf" }, kBand));
    layout.add (makeFloat (i::threshold, "Threshold", linearRange (-60.0f, 0.0f, 0.1f), -30.0f, "dB", 1));
    layout.add (makeBool (i::autoThreshold, "Auto Threshold", false));
    layout.add (makeFloat (i::ratio, "Ratio", linearRange (1.0f, 20.0f, 0.1f), 4.0f, {}, 1,
                           [] (float v, int) { return juce::String (v, 1) + ":1"; }));
    layout.add (makeFloat (i::range, "Range", linearRange (-24.0f, 0.0f, 0.1f), -12.0f, "dB", 1));
    layout.add (makeFloat (i::attack, "Attack", logRange (0.1f, 20.0f), 1.0f, {}, 2,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeFloat (i::release, "Release", logRange (5.0f, 500.0f), 80.0f, {}, 1,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeFloat (i::lookahead, "Lookahead", linearRange (0.0f, 5.0f, 0.1f), 1.0f, {}, 1,
                           [] (float v, int) { return juce::String (v, 1) + " ms"; }, parseMilliseconds));
    layout.add (makeChoice (i::listen, "Listen", { "Off", "Detector", "Removed signal" }, kListenOff));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return layout;
}

SibilanceReducerProcessor::SibilanceReducerProcessor()
    : OfxProcessor (makeBuses(), "SibilanceReducer", createLayout()),
      presets (apvts, "SibilanceReducer", makeFactoryPresets())
{
    registerStrings();

    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw = { get (i::detLow), get (i::detHigh), get (i::suppLow), get (i::suppHigh), get (i::linkBands), get (i::mode),
            get (i::filterShape), get (i::threshold), get (i::autoThreshold), get (i::ratio), get (i::range),
            get (i::attack), get (i::release), get (i::lookahead), get (i::listen), get (i::mix), get (i::outGain),
            get (suite_ids::mono) };

    apvts.addParameterListener (ids::lookahead, this);
}

SibilanceReducerProcessor::~SibilanceReducerProcessor()
{
    apvts.removeParameterListener (ids::lookahead, this);
}

juce::AudioProcessorEditor* SibilanceReducerProcessor::createEditor()
{
    return new SibilanceReducerEditor (*this);
}

int SibilanceReducerProcessor::computeLatency() const noexcept
{
    return Engine::lookaheadSamples (raw.lookahead->load(), currentSampleRate);
}

void SibilanceReducerProcessor::parameterChanged (const juce::String&, float)
{
    setLatencySamples (computeLatency());
}

void SibilanceReducerProcessor::prepareDsp (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (computeLatency());
}

void SibilanceReducerProcessor::onHostReset() noexcept
{
    // detector/suppression filters, band and wide detectors, lookahead delays, gain reduction
    engine.reset();
}

Params SibilanceReducerProcessor::readParams() const noexcept
{
    Params p;
    p.detLow = raw.detLow->load();
    p.detHigh = raw.detHigh->load();
    p.suppLow = raw.suppLow->load();
    p.suppHigh = raw.suppHigh->load();
    p.linkBands = raw.linkBands->load() > 0.5f;
    p.mode = (int) raw.mode->load();
    p.filterShape = (int) raw.filterShape->load();
    p.threshold = raw.threshold->load();
    p.autoThreshold = raw.autoThreshold->load() > 0.5f;
    p.ratio = raw.ratio->load();
    p.range = raw.range->load();
    p.attack = raw.attack->load();
    p.release = raw.release->load();
    p.lookahead = raw.lookahead->load();
    p.listen = (int) raw.listen->load();
    p.mix = raw.mix->load();
    p.outGain = raw.outGain->load();
    p.mono = raw.mono->load() > 0.5f;
    return p;
}

void SibilanceReducerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const Params p = readParams();
    BlockMeters m;
    engine.process (p, buffer.getWritePointer (0), buffer.getWritePointer (1), n, m);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
    meters.holdMax (kMeterReduction, (float) m.reductionDb);
    meters.set (kMeterDetector, (float) m.detectorDb);
}
} // namespace ofx::sibilancereducer
