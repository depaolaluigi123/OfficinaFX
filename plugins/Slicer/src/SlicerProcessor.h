// Officina Slicer - processor.
#pragma once

#include "SlicerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::slicer
{
class SlicerProcessor : public core::OfxProcessor
{
public:
    SlicerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getCurrentStep() const noexcept { return currentStep.load(); }
    /** The steps in force: the ready pattern, or the step parameters when the pattern is Custom. */
    Params readParams() const noexcept;
    /** Message thread: before a step is edited, copies the ready pattern into the step parameters and selects Custom. */
    void makeCustom();

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    struct Raw
    {
        std::atomic<float>*level, *tie, *chance, *pan, *filter, *mark;
    };
    Raw raw[kSteps] {};
    Engine engine;
    std::atomic<int> currentStep { -1 };
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlicerProcessor)
};
} // namespace ofx::slicer
