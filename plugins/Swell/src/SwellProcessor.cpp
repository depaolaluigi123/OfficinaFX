#include "SwellProcessor.h"

#include "Sync.h"
#include "SwellEditor.h"
#include "SwellPresets.h"

#include <ofx/dsp/TempoSync.h>

namespace ofx::swell
{
using namespace core;

juce::AudioProcessor::BusesProperties SwellProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
}

juce::AudioProcessorValueTreeState::ParameterLayout SwellProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout l;
    auto add = [&l] (const char* id, const char* name, juce::NormalisableRange<float> range, float def, int decimals, const char* unit)
    {
        const juce::String u (unit);
        l.add (makeFloat (id, name, range, def, {}, decimals, [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; }));
    };
    add (i::attack, "Attack", logRange (5.0f, 8000.0f), 404.0f, 0, "ms");
    l.add (makeChoice (i::sync, "Attack sync", sync::choices(), 0));
    l.add (makeChoice (i::curve, "Curve", { "Linear", "Exponential", "S shape" }, kLinear));
    add (i::sensitivity, "Sensitivity", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    l.add (makeChoice (i::retrigger, "Retrigger", { "Every note", "After silence" }, kEveryNote));
    add (i::threshold, "Threshold", linearRange (-80.0f, -10.0f, 0.1f), -50.0f, 1, "dB");
    add (i::hold, "Hold", linearRange (0.0f, 500.0f, 1.0f), 0.0f, 0, "ms");
    add (i::release, "Release", logRange (5.0f, 2000.0f), 50.0f, 0, "ms");
    add (i::depth, "Depth", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::filter, "Filter amount", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (i::resonance, "Resonance", linearRange (0.0f, 100.0f, 0.1f), 20.0f, 0, "%");
    add (i::lookAhead, "Look ahead", linearRange (0.0f, 10.0f, 0.1f), 0.0f, 1, "ms");
    l.add (makeChoice (i::source, "Trigger source", { "Input", "Sidechain" }, kFromInput));
    add (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::output, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, 1, "dB");
    return l;
}

SwellProcessor::SwellProcessor()
    : OfxProcessor (makeBuses(), "Swell", createLayout()),
      presets (apvts, "Swell", makeFactoryPresets())
{
    registerStrings();
    apvts.addParameterListener (ids::lookAhead, this);
}

SwellProcessor::~SwellProcessor()
{
    apvts.removeParameterListener (ids::lookAhead, this);
}

juce::AudioProcessorEditor* SwellProcessor::createEditor()
{
    return new SwellEditor (*this);
}

int SwellProcessor::lookAheadSamples() const noexcept
{
    return (int) std::lround ((double) apvts.getRawParameterValue (ids::lookAhead)->load() * 0.001 * sampleRate);
}

void SwellProcessor::parameterChanged (const juce::String&, float)
{
    setLatencySamples (lookAheadSamples());
}

void SwellProcessor::prepareDsp (double newRate, int)
{
    sampleRate = newRate;
    engine.prepare (sampleRate);
    untilHistory = 0;
    setLatencySamples (lookAheadSamples());
}

void SwellProcessor::onHostReset() noexcept
{
    engine.reset();
}

void SwellProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    namespace i = ids;
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    Params p;
    p.attackSeconds = get (i::attack) * 0.001;
    const int division = (int) std::lround (get (i::sync));
    if (division > 0)
        p.attackSeconds = std::min (16.0, sync::beats (division) * 60.0 / std::max (1.0, dsp::readHostTempo (getPlayHead()).bpm));
    p.curve = (int) std::lround (get (i::curve));
    p.sensitivity = get (i::sensitivity) * 0.01;
    p.retrigger = (int) std::lround (get (i::retrigger));
    p.thresholdDb = get (i::threshold);
    p.holdSeconds = get (i::hold) * 0.001;
    p.releaseSeconds = get (i::release) * 0.001;
    p.depth = get (i::depth) * 0.01;
    p.filter = get (i::filter) * 0.01;
    p.resonance = get (i::resonance) * 0.01;
    p.lookAhead = lookAheadSamples();
    p.mix = get (i::mix) * 0.01;
    p.outGain = dsp::dbToGain (get (i::output));
    p.mono = isMonoOn();

    const bool useSide = get (i::source) > 0.5 && isSidechainActive() && buffer.getNumChannels() >= 4;
    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    const int step = std::max (1, (int) (sampleRate / kHistoryHz));
    for (int pos = 0; pos < n;)
    {
        if (untilHistory <= 0)
            untilHistory = step;
        const int m = std::min (n - pos, untilHistory);
        engine.process (p, l + pos, r + pos, useSide ? buffer.getReadPointer (2) + pos : nullptr,
                        useSide ? buffer.getReadPointer (3) + pos : nullptr, m);
        peakInStep = std::max (peakInStep, (float) engine.currentLevel());
        pos += m;
        untilHistory -= m;
        if (untilHistory == 0)
        {
            const int w = writeIndex.load();
            levels[(size_t) w].store (peakInStep);
            gains[(size_t) w].store ((float) engine.currentGain());
            writeIndex.store ((w + 1) % kHistory);
            peakInStep = 0.0f;
        }
    }
    meters.holdMax (kMeterOutL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
}
} // namespace ofx::swell
