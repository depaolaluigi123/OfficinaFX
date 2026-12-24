// Officina Flanger - processor.
#pragma once

#include "FlangerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::flanger
{
class FlangerProcessor : public core::OfxProcessor
{
public:
    FlangerProcessor();
    ~FlangerProcessor() override = default;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 2.0; }

    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    Engine engine;
    std::atomic<float> *delayP, *depthP, *rateP, *syncP, *waveformP, *feedbackP, *invertP, *stereoP, *independentP,
        *rateRP, *depthRP, *feedbackRP, *filterOnP, *filterTypeP, *filterFreqP, *tapeP, *stopP, *mixP, *gainP, *monoP;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlangerProcessor)
};
} // namespace ofx::flanger