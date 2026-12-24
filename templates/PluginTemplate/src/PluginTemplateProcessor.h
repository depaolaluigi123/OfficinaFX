#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::pluginTemplate
{
class PluginTemplateProcessor : public core::OfxProcessor
{
public:
    PluginTemplateProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    /** Required by the shared editor header bar and by ofxtest::checkPresetsProcess(). */
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    std::atomic<float>* gainParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    juce::SmoothedValue<float> smoothedGain;
    core::PresetManager presets;
};
} // namespace ofx::pluginTemplate