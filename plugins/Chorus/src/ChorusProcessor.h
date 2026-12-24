#pragma once

#include "ChorusEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::chorus
{
/** Chorus (1..4 voices) and ensemble (three taps with a slow and a fast sine) built on modulated delay lines,
    with a low cut and a tone low-pass on the wet signal only. No latency. */
class ChorusProcessor : public core::OfxProcessor
{
public:
    ChorusProcessor();
    ~ChorusProcessor() override = default;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Slow LFO phase (cycles) at the end of the last block; for the editor's animation. */
    float getLfoPhase() const noexcept { return lfoPhase.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    Engine engine;
    std::atomic<float> *modeP, *voicesP, *rateP, *depthP, *delayP, *widthP, *lowCutP, *toneP, *mixP, *outGainP;
    std::atomic<float> lfoPhase { 0.0f };
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusProcessor)
};
} // namespace ofx::chorus
