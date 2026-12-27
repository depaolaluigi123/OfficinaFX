// Officina Octaver - processor.
#pragma once

#include "OctaverEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::octaver
{
class OctaverProcessor : public core::OfxProcessor
{
public:
    OctaverProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    double getTailLengthSeconds() const override { return 0.3; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    Engine engine;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OctaverProcessor)
};
} // namespace ofx::octaver
