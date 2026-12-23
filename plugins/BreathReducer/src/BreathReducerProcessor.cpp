#include "BreathReducerProcessor.h"

#include "BreathReducerEditor.h"
#include "BreathReducerIds.h"
#include "BreathReducerPresets.h"
#include "BreathReducerStrings.h"

namespace ofx::breathreducer
{
using namespace core;

juce::AudioProcessor::BusesProperties BreathReducerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout BreathReducerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::energyThreshold, "Energy threshold", linearRange (-60.0f, -10.0f, 0.5f), -35.0f, "dB", 1));
    l.add (makeFloat (ids::breathThreshold, "Breath threshold", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::reduction, "Reduction", linearRange (-40.0f, 0.0f, 0.5f), -12.0f, "dB", 1));
    l.add (makeFloat (ids::fadeIn, "Fade in", linearRange (1.0f, 100.0f, 0.5f), 10.0f, "ms", 1));
    l.add (makeFloat (ids::fadeOut, "Fade out", linearRange (1.0f, 100.0f, 0.5f), 30.0f, "ms", 1));
    l.add (makeFloat (ids::roomTone, "Room tone", linearRange (-80.0f, 0.0f, 0.5f), -80.0f, "dB", 1));
    l.add (makeChoice (ids::monitor, "Monitor", { "Output", "Breaths only", "Voice only" }, kOutput));
    return l;
}

BreathReducerProcessor::BreathReducerProcessor()
    : OfxProcessor (makeBuses(), "BreathReducer", createLayout()),
      presets (apvts, "BreathReducer", makeFactoryPresets())
{
    registerStrings();
    energy = apvts.getRawParameterValue (ids::energyThreshold);
    breath = apvts.getRawParameterValue (ids::breathThreshold);
    reduction = apvts.getRawParameterValue (ids::reduction);
    fadeIn = apvts.getRawParameterValue (ids::fadeIn);
    fadeOut = apvts.getRawParameterValue (ids::fadeOut);
    room = apvts.getRawParameterValue (ids::roomTone);
    monitor = apvts.getRawParameterValue (ids::monitor);
}

juce::AudioProcessorEditor* BreathReducerProcessor::createEditor()
{
    return new BreathReducerEditor (*this);
}

void BreathReducerProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (engine.getLatency());
}

void BreathReducerProcessor::onHostReset() noexcept
{
    engine.reset(); // delay and analysis rings, gain, room-tone floors: as after prepare
}

void BreathReducerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;
    EngineParams p;
    p.energyDb = energy->load();
    p.breathThr = breath->load() * 0.01f;
    p.reductionDb = juce::jmin (0.0f, reduction->load());
    p.fadeInMs = fadeIn->load();
    p.fadeOutMs = fadeOut->load();
    p.roomDb = room->load();
    p.monitor = (int) monitor->load();
    const bool mono = isMonoOn();
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);
    float peak[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        engine.process (l[i], r[i], mono, p);
        l[i] = juce::jlimit (-16.0f, 16.0f, std::isfinite (l[i]) ? l[i] : 0.0f);
        r[i] = juce::jlimit (-16.0f, 16.0f, std::isfinite (r[i]) ? r[i] : 0.0f);
        peak[0] = juce::jmax (peak[0], std::abs (l[i]));
        peak[1] = juce::jmax (peak[1], std::abs (r[i]));
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::breathreducer
