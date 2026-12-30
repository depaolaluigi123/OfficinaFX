#include "OctaverProcessor.h"

#include "OctaverEditor.h"
#include "OctaverPresets.h"

#include <ofx/dsp/Math.h>

namespace ofx::octaver
{
using namespace core;

juce::AudioProcessor::BusesProperties OctaverProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout OctaverProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto add = [&l] (const char* id, const juce::String& name, juce::NormalisableRange<float> range, float def, int decimals, const char* unit)
    {
        const juce::String u (unit);
        l.add (makeFloat (id, name.toRawUTF8(), range, def, {}, decimals,
                          [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; }));
    };
    l.add (makeChoice (ids::engine, "Engine", { "Mono", "Poly" }, kMonoEngine));
    static const char* names[kVoices] = { "-2 octaves", "-1 octave", "Direct", "+1 octave", "+2 octaves" };
    static constexpr float defaults[kVoices] = { 50.0f, 100.0f, 100.0f, 0.0f, 0.0f };
    for (int v = 0; v < kVoices; ++v)
    {
        const juce::String n (names[v]);
        add (ids::level[v], n + " level", linearRange (0.0f, 200.0f, 0.1f), defaults[v], 0, "%");
        l.add (makeBool (ids::on[v], (n + " on").toRawUTF8(), true));
        add (ids::pan[v], n + " pan", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, 0, "%");
    }
    add (ids::subTone, "Sub tone", logRange (100.0f, 5000.0f), 5000.0f, 0, "Hz");
    add (ids::subDrive, "Sub drive", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (ids::lowCut, "Direct low cut", logRange (20.0f, 1000.0f), 20.0f, 0, "Hz");
    add (ids::upTone, "Up tone", logRange (500.0f, 12000.0f), 12000.0f, 0, "Hz");
    add (ids::sensitivity, "Tracking sensitivity", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (ids::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (ids::output, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, 1, "dB");
    return l;
}

OctaverProcessor::OctaverProcessor()
    : OfxProcessor (makeBuses(), "Octaver", createLayout()),
      presets (apvts, "Octaver", makeFactoryPresets())
{
    registerStrings();
}

juce::AudioProcessorEditor* OctaverProcessor::createEditor()
{
    return new OctaverEditor (*this);
}

void OctaverProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

void OctaverProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params OctaverProcessor::readParams() const noexcept
{
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    Params p;
    p.engine = (int) std::lround (get (ids::engine));
    for (int v = 0; v < kVoices; ++v)
    {
        p.gain[v] = get (ids::on[v]) > 0.5 ? get (ids::level[v]) * 0.01 : 0.0;
        p.pan[v] = get (ids::pan[v]) * 0.01;
    }
    p.subTone = get (ids::subTone);
    p.subDrive = get (ids::subDrive) * 0.01;
    p.lowCut = get (ids::lowCut);
    p.upTone = get (ids::upTone);
    p.sensitivity = get (ids::sensitivity) * 0.01;
    p.mix = get (ids::mix) * 0.01;
    p.outGain = dsp::dbToGain (get (ids::output));
    p.mono = isMonoOn();
    return p;
}

void OctaverProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    engine.process (readParams(), buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    meters.holdMax (kMeterOutL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
}
} // namespace ofx::octaver
