#pragma once

#include "BreathReducerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::breathreducer
{
class BreathReducerProcessor : public core::OfxProcessor
{
public:
    BreathReducerProcessor();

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

    std::atomic<float> *energy, *breath, *reduction, *fadeIn, *fadeOut, *room, *monitor;
    Engine engine;
    core::PresetManager presets;
};
} // namespace ofx::breathreducer
