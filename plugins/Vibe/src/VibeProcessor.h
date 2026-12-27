// Officina Vibe - processor.
#pragma once

#include "VibeEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::vibe
{
class VibeProcessor : public core::OfxProcessor
{
public:
    VibeProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    double getTailLengthSeconds() const override { return 0.3; }

    float getBrightness (int channel) const noexcept { return brightness[channel].load(); }
    /** The settings in force, for the drawing. */
    Params readParams() const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    Engine engine;
    std::atomic<float> brightness[2] {};
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VibeProcessor)
};
} // namespace ofx::vibe
