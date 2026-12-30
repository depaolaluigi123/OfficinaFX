#include "VibeProcessor.h"

#include "Sync.h"
#include "VibeEditor.h"
#include "VibePresets.h"

#include <ofx/dsp/TempoSync.h>

namespace ofx::vibe
{
using namespace core;

juce::AudioProcessor::BusesProperties VibeProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout VibeProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout l;
    auto add = [&l] (const char* id, const char* name, juce::NormalisableRange<float> range, float def, int decimals, const char* unit)
    {
        const juce::String u (unit);
        l.add (makeFloat (id, name, range, def, {}, decimals, [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; }));
    };
    l.add (makeChoice (i::mode, "Mode", { "Chorus", "Vibrato" }, kChorus));
    add (i::speed, "Speed", logRange (0.5f, 10.0f), 2.236f, 2, "Hz");
    l.add (makeChoice (i::sync, "Sync", sync::choices(), 0));
    add (i::intensity, "Intensity", linearRange (0.0f, 100.0f, 0.1f), 70.0f, 0, "%");
    add (i::asymmetry, "Wave asymmetry", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (i::inertia, "Lamp inertia", linearRange (0.0f, 300.0f, 1.0f), 100.0f, 0, "%");
    add (i::centre, "Centre", linearRange (-2.0f, 2.0f, 0.01f), 0.0f, 2, "oct");
    add (i::spread, "Stage spread", linearRange (0.0f, 200.0f, 1.0f), 100.0f, 0, "%");
    add (i::feedback, "Feedback", linearRange (-90.0f, 90.0f, 0.1f), 0.0f, 0, "%");
    add (i::drive, "Input drive", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (i::phase, "Stereo phase", linearRange (0.0f, 180.0f, 1.0f), 0.0f, 0, "deg");
    add (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::volume, "Volume", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, 1, "dB");
    return l;
}

VibeProcessor::VibeProcessor()
    : OfxProcessor (makeBuses(), "Vibe", createLayout()),
      presets (apvts, "Vibe", makeFactoryPresets())
{
    registerStrings();
}

juce::AudioProcessorEditor* VibeProcessor::createEditor()
{
    return new VibeEditor (*this);
}

void VibeProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

void VibeProcessor::onHostReset() noexcept
{
    engine.reset();
}

Params VibeProcessor::readParams() const noexcept
{
    namespace i = ids;
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    Params p;
    p.mode = (int) std::lround (get (i::mode));
    p.hz = get (i::speed);
    p.intensity = get (i::intensity) * 0.01;
    p.asymmetry = get (i::asymmetry) * 0.01;
    p.inertia = get (i::inertia) * 0.01;
    p.centre = get (i::centre);
    p.spread = get (i::spread) * 0.01;
    p.feedback = get (i::feedback) * 0.01;
    p.drive = get (i::drive) * 0.01;
    p.phaseDeg = get (i::phase);
    p.mix = get (i::mix) * 0.01;
    p.volume = dsp::dbToGain (get (i::volume));
    p.mono = isMonoOn();
    return p;
}

void VibeProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    auto p = readParams();
    const int division = (int) std::lround (apvts.getRawParameterValue (ids::sync)->load());
    if (division > 0)
    {
        const auto tempo = dsp::readHostTempo (getPlayHead());
        const double beats = sync::beats (division);
        p.hz = dsp::beatsToHz (tempo.bpm, beats);
        if (tempo.playing && tempo.hasPpq)
        {
            p.lock = true;
            p.position = tempo.ppq / beats;
        }
    }
    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    engine.process (p, buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    meters.holdMax (kMeterOutL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    for (int c = 0; c < 2; ++c)
        brightness[c].store ((float) engine.brightness (c));
}
} // namespace ofx::vibe
