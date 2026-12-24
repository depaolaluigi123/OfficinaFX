#pragma once

#include "ConsoleSaturationEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::consolesaturation
{
class ConsoleSaturationProcessor : public core::OfxProcessor
{
public:
    ConsoleSaturationProcessor();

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

    std::atomic<float>*modelP, *driveP, *inTrimP, *outTrimP, *noiseP, *crosstalkP, *variationP, *styleP, *highPassP,
        *toneLowP, *toneHighP, *bassLiftP, *spreadP, *mixP;
    ConsoleSaturationEngine engine;
    core::PresetManager presets;
};
} // namespace ofx::consolesaturation
