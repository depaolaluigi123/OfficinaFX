// Officina Rotary Speaker - processor.
#pragma once

#include "RotarySpeakerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::rotary
{
class RotaryProcessor : public core::OfxProcessor
{
public:
    RotaryProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.05; }

    /** For the editor: current speed (Hz) and angle (cycles) of the horn (0) and the drum (1), and the speed in force. */
    float getRotorHz (int k) const noexcept { return rotorHz[k].load(); }
    float getRotorPhase (int k) const noexcept { return rotorPhase[k].load(); }
    int getActiveSpeed() const noexcept { return activeSpeed.load(); }

protected:
    void processMidi (const juce::MidiBuffer&) noexcept override;
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() noexcept;

    Engine engine;
    int midiSpeed = -1, lastParamSpeed = -1; // audio thread: the MIDI choice holds until the parameter moves
    bool pedalDown = false;
    std::atomic<float> rotorHz[2] {}, rotorPhase[2] {};
    std::atomic<int> activeSpeed { 0 };
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RotaryProcessor)
};
} // namespace ofx::rotary
