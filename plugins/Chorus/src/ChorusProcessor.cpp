#include "ChorusProcessor.h"

#include "ChorusEditor.h"
#include "ChorusIds.h"
#include "ChorusPresets.h"
#include "ChorusStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::chorus
{
using namespace core;

namespace
{
    TextFn unitText (int decimals, const char* unit)
    {
        const juce::String u (unit);
        return [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; };
    }
} // namespace

juce::AudioProcessor::BusesProperties ChorusProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout ChorusProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout l;
    l.add (makeChoice (i::mode, "Mode", { "Chorus", "Ensemble" }, kChorus));
    l.add (makeFloat (i::voices, "Voices", linearRange (1.0f, 4.0f, 1.0f), 2.0f, {}, 0,
                      [] (float v, int) { return juce::String ((int) std::lround (v)); }));
    l.add (makeFloat (i::rate, "Rate", logRange (0.05f, 8.0f), 0.6f, {}, 2, unitText (2, "Hz")));
    l.add (makeFloat (i::depth, "Depth", linearRange (0.0f, 100.0f, 0.1f), 40.0f, {}, 0, unitText (0, "%")));
    l.add (makeFloat (i::delay, "Delay", linearRange (2.0f, 30.0f, 0.1f), 10.0f, {}, 1,
                      [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    l.add (makeFloat (i::width, "Width", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, unitText (0, "%")));
    l.add (makeFloat (i::lowCut, "Low cut", logRange (20.0f, 500.0f), 100.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    l.add (makeFloat (i::tone, "Tone", logRange (1000.0f, 20000.0f), 12000.0f, {}, 0,
                      [] (float v, int) { return formatFrequency (v); }, parseFrequency));
    l.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 50.0f, {}, 0, unitText (0, "%")));
    l.add (makeFloat (i::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, {}, 1, unitText (1, "dB")));
    return l;
}

ChorusProcessor::ChorusProcessor()
    : OfxProcessor (makeBuses(), "Chorus", createLayout()),
      presets (apvts, "Chorus", makeFactoryPresets())
{
    registerStrings();
    namespace i = ids;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    modeP = get (i::mode);
    voicesP = get (i::voices);
    rateP = get (i::rate);
    depthP = get (i::depth);
    delayP = get (i::delay);
    widthP = get (i::width);
    lowCutP = get (i::lowCut);
    toneP = get (i::tone);
    mixP = get (i::mix);
    outGainP = get (i::outGain);
}

juce::AudioProcessorEditor* ChorusProcessor::createEditor()
{
    return new ChorusEditor (*this);
}

void ChorusProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

void ChorusProcessor::onHostReset() noexcept
{
    engine.clearHistory();
}

Params ChorusProcessor::readParams() const noexcept
{
    Params p;
    p.mode = (int) std::lround ((double) modeP->load());
    p.voices = (int) std::lround ((double) voicesP->load());
    p.rate = (double) rateP->load();
    p.depth = (double) depthP->load() * 0.01;
    p.delayMs = (double) delayP->load();
    p.width = (double) widthP->load() * 0.01;
    p.lowCutHz = (double) lowCutP->load();
    p.toneHz = (double) toneP->load();
    p.mix = (double) mixP->load() * 0.01;
    p.outGain = dsp::dbToGain ((double) outGainP->load());
    p.mono = isMonoOn();
    return p;
}

void ChorusProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    BlockMeters m;
    engine.process (readParams(), buffer.getWritePointer (0), buffer.getWritePointer (1), n, m);
    lfoPhase.store ((float) m.phase);

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (m.inPeak[0]));
    meters.holdMax (kMeterInR, (float) gainToDb (m.inPeak[1]));
    meters.holdMax (kMeterOutL, (float) gainToDb (m.outPeak[0]));
    meters.holdMax (kMeterOutR, (float) gainToDb (m.outPeak[1]));
}
} // namespace ofx::chorus
