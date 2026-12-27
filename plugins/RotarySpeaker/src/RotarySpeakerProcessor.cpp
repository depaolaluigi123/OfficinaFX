#include "RotarySpeakerProcessor.h"

#include "RotarySpeakerEditor.h"
#include "RotarySpeakerIds.h"
#include "RotarySpeakerPresets.h"

namespace ofx::rotary
{
using namespace core;

juce::AudioProcessor::BusesProperties RotaryProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout RotaryProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout l;
    auto add = [&l] (const char* id, const char* name, juce::NormalisableRange<float> range, float def, int decimals, const char* unit)
    {
        const juce::String u (unit);
        l.add (makeFloat (id, name, range, def, {}, decimals, [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; }));
    };
    l.add (makeChoice (i::speed, "Speed", { "Slow", "Fast", "Brake" }, kSlow));
    add (i::hornSlow, "Horn slow", logRange (0.2f, 2.0f), 0.8f, 2, "Hz");
    add (i::hornFast, "Horn fast", logRange (3.0f, 10.0f), 6.7f, 2, "Hz");
    add (i::drumSlow, "Drum slow", logRange (0.2f, 2.0f), 0.7f, 2, "Hz");
    add (i::drumFast, "Drum fast", logRange (3.0f, 10.0f), 5.7f, 2, "Hz");
    add (i::hornAccel, "Horn spin up", logRange (0.05f, 5.0f), 0.3f, 2, "s");
    add (i::hornDecel, "Horn spin down", logRange (0.05f, 5.0f), 0.3f, 2, "s");
    add (i::drumAccel, "Drum spin up", logRange (0.05f, 8.0f), 1.3f, 2, "s");
    add (i::drumDecel, "Drum spin down", logRange (0.05f, 8.0f), 1.3f, 2, "s");
    add (i::crossover, "Crossover", logRange (300.0f, 2000.0f), 800.0f, 0, "Hz");
    add (i::drive, "Drive", linearRange (0.0f, 100.0f, 0.1f), 20.0f, 0, "%");
    add (i::tone, "Tone", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, 1, "dB");
    add (i::balance, "Horn/drum balance", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (i::distance, "Mic distance", linearRange (0.0f, 100.0f, 0.1f), 30.0f, 0, "%");
    add (i::angle, "Mic angle", linearRange (0.0f, 180.0f, 1.0f), 90.0f, 0, "deg");
    add (i::width, "Width", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::cabinet, "Cabinet", linearRange (0.0f, 100.0f, 0.1f), 0.0f, 0, "%");
    add (i::hornDoppler, "Horn doppler", linearRange (0.0f, 200.0f, 0.1f), 100.0f, 0, "%");
    add (i::hornDepth, "Horn level depth", linearRange (0.0f, 200.0f, 0.1f), 100.0f, 0, "%");
    add (i::drumDoppler, "Drum doppler", linearRange (0.0f, 200.0f, 0.1f), 100.0f, 0, "%");
    add (i::drumDepth, "Drum level depth", linearRange (0.0f, 200.0f, 0.1f), 100.0f, 0, "%");
    add (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::output, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, 1, "dB");
    l.add (makeChoice (i::midi, "MIDI switch", { "Off", "Mod wheel", "Sustain pedal" }, kMidiOff));
    return l;
}

RotaryProcessor::RotaryProcessor()
    : OfxProcessor (makeBuses(), "Rotary Speaker", createLayout()),
      presets (apvts, "Rotary Speaker", makeFactoryPresets())
{
    registerStrings();
}

juce::AudioProcessorEditor* RotaryProcessor::createEditor()
{
    return new RotaryEditor (*this);
}

void RotaryProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (engine.latency());
    midiSpeed = lastParamSpeed = -1;
    pedalDown = false;
}

void RotaryProcessor::onHostReset() noexcept
{
    engine.reset();
}

void RotaryProcessor::processMidi (const juce::MidiBuffer& midi) noexcept
{
    const int what = (int) std::lround (apvts.getRawParameterValue (ids::midi)->load());
    if (what == kMidiOff)
    {
        midiSpeed = -1;
        return;
    }
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (what == kModWheel && m.isControllerOfType (1))
            midiSpeed = m.getControllerValue() >= 64 ? kFast : kSlow;
        else if (what == kSustain && m.isControllerOfType (64))
        {
            const bool down = m.getControllerValue() >= 64;
            if (down && ! pedalDown) // each press changes between slow and fast
            {
                const int now = midiSpeed >= 0 ? midiSpeed : (int) std::lround (apvts.getRawParameterValue (ids::speed)->load());
                midiSpeed = now == kFast ? kSlow : kFast;
            }
            pedalDown = down;
        }
    }
}

Params RotaryProcessor::readParams() noexcept
{
    namespace i = ids;
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    Params p;
    const int chosen = (int) std::lround (get (i::speed));
    if (chosen != lastParamSpeed)
    {
        if (lastParamSpeed >= 0)
            midiSpeed = -1;
        lastParamSpeed = chosen;
    }
    p.speed = midiSpeed >= 0 ? midiSpeed : chosen;
    p.slowHz[0] = get (i::hornSlow);
    p.slowHz[1] = get (i::drumSlow);
    p.fastHz[0] = get (i::hornFast);
    p.fastHz[1] = get (i::drumFast);
    p.accel[0] = get (i::hornAccel);
    p.accel[1] = get (i::drumAccel);
    p.decel[0] = get (i::hornDecel);
    p.decel[1] = get (i::drumDecel);
    p.crossover = get (i::crossover);
    p.drive = get (i::drive) * 0.01;
    p.toneDb = get (i::tone);
    p.balance = get (i::balance) * 0.01;
    p.distance = get (i::distance) * 0.01;
    p.angleDeg = get (i::angle);
    p.width = get (i::width) * 0.01;
    p.cabinet = get (i::cabinet) * 0.01;
    p.doppler[0] = get (i::hornDoppler) * 0.01;
    p.doppler[1] = get (i::drumDoppler) * 0.01;
    p.depth[0] = get (i::hornDepth) * 0.01;
    p.depth[1] = get (i::drumDepth) * 0.01;
    p.mix = get (i::mix) * 0.01;
    p.outGain = dsp::dbToGain (get (i::output));
    p.mono = isMonoOn();
    return p;
}

void RotaryProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    const auto p = readParams();
    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    engine.process (p, buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    meters.holdMax (kMeterOutL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    for (int k = 0; k < 2; ++k)
    {
        rotorHz[k].store ((float) engine.speedHz (k));
        rotorPhase[k].store ((float) engine.rotorPhase (k));
    }
    activeSpeed.store (p.speed);
}
} // namespace ofx::rotary
