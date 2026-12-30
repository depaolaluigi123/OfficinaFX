// OfficinaFX Synth - the processor. GPLv3.
#pragma once

#include "Engine.h"
#include "SynthParams.h"

#include <ofx/core/OfxProcessor.h>

#include <memory>

namespace ofx::synth
{
class SynthProcessor : public core::OfxProcessor
{
public:
    SynthProcessor();

    core::PresetManager& getPresets() noexcept override { return presets; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override;

    /** The keyboard of the editor (message thread). velocity 0 lets the note go. */
    void keyFromEditor (int note, float velocity) noexcept;
    bool isSounding (int note) const noexcept { return engine->isSounding (note); }
    const Engine& getEngine() const noexcept { return *engine; }
    float value (int index) const noexcept { return values[(size_t) index]->load(); }

protected:
    void processMidi (const juce::MidiBuffer&) noexcept override;
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>&) override;

private:
    static BusesProperties makeBuses();
    void readParameters() noexcept;

    static constexpr int kMaxEvents = 4096, kKeyQueue = 256;

    core::PresetManager presets;
    std::unique_ptr<Engine> engine; ///< large: kept off the stack of the tests
    std::array<std::atomic<float>*, kNumParams> values {};
    std::vector<MidiEvent> events;
    int numEvents = 0;
    juce::AbstractFifo keyFifo { kKeyQueue };
    std::array<MidiEvent, kKeyQueue> keyQueue;
};
} // namespace ofx::synth
