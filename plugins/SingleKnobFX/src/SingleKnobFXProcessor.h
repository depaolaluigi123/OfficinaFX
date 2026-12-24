#pragma once

#include "SingleKnobFXEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::singleknobfx
{
class SingleKnobFXProcessor : public core::OfxProcessor
{
public:
    SingleKnobFXProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    std::atomic<float>*typeP, *knobP, *resP, *inP, *offP, *rateP;
    Engine engine;
    core::PresetManager presets;
};
} // namespace ofx::singleknobfx
