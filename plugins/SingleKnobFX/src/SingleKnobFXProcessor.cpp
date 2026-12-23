#include "SingleKnobFXProcessor.h"

#include "SingleKnobFXEditor.h"
#include "SingleKnobFXIds.h"
#include "SingleKnobFXPresets.h"
#include "SingleKnobFXStrings.h"

#include <ofx/dsp/TempoSync.h>

namespace ofx::singleknobfx
{
using namespace core;

juce::AudioProcessor::BusesProperties SingleKnobFXProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout SingleKnobFXProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::type, "Type", { "Bright", "Saturate", "Sweep", "Loud", "Weight", "Squeeze", "Pump", "Space" }, kTrebleBoost));
    l.add (makeFloat (ids::knob, "Knob", linearRange (0.0f, 10.0f, 0.01f), 0.0f, "", 1));
    l.add (makeFloat (ids::resonance, "Resonance", linearRange (0.0f, 100.0f, 0.1f), 25.0f, "%", 0));
    l.add (makeFloat (ids::input, "Input", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::offset, "Offset", linearRange (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (makeChoice (ids::rate, "Rate", { "1/4", "1/8", "1/2", "1 bar" }, 0));
    return l;
}

SingleKnobFXProcessor::SingleKnobFXProcessor()
    : OfxProcessor (makeBuses(), "SingleKnobFX", createLayout()),
      presets (apvts, "SingleKnobFX", makeFactoryPresets())
{
    registerStrings();
    typeP = apvts.getRawParameterValue (ids::type);
    knobP = apvts.getRawParameterValue (ids::knob);
    resP = apvts.getRawParameterValue (ids::resonance);
    inP = apvts.getRawParameterValue (ids::input);
    offP = apvts.getRawParameterValue (ids::offset);
    rateP = apvts.getRawParameterValue (ids::rate);
}

juce::AudioProcessorEditor* SingleKnobFXProcessor::createEditor() { return new SingleKnobFXEditor (*this); }

void SingleKnobFXProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void SingleKnobFXProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    Settings s;
    s.type = std::clamp ((int) typeP->load(), 0, (int) kNumTypes - 1);
    s.knob = knobP->load();
    s.resonance = resP->load();
    s.inputDb = inP->load();
    s.offset = offP->load();
    s.rate = (int) rateP->load();
    const auto tempo = dsp::readHostTempo (getPlayHead());
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    if (isMonoOn())
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);
    engine.process (s, tempo, l, r, n);
    if (isMonoOn())
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);
    float pk[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        pk[0] = std::max (pk[0], std::abs (l[i]));
        pk[1] = std::max (pk[1], std::abs (r[i]));
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (pk[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (pk[1]));
}
} // namespace ofx::singleknobfx
