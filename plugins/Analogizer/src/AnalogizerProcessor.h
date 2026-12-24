#pragma once

#include "AnalogizerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::analogizer
{
class AnalogizerProcessor : public core::OfxProcessor
{
public:
    AnalogizerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    std::atomic<float>* activeP = nullptr;
    std::atomic<float>* intensityP = nullptr;
    AnalogizerEngine engine;
    core::PresetManager presets;
};
} // namespace ofx::analogizer
