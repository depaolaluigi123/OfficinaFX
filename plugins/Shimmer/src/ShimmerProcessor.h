// Officina Shimmer - processor.
#pragma once

#include "ShimmerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/TempoSync.h>

#include <atomic>

namespace ofx::shimmer
{
class ShimmerProcessor : public core::OfxProcessor
{
public:
    ShimmerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    double getTailLengthSeconds() const override;

    float getReturnLevel() const noexcept { return returnLevel.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams (double bpm) const noexcept;

    Engine engine;
    std::atomic<float> returnLevel { 0.0f };
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShimmerProcessor)
};
} // namespace ofx::shimmer
