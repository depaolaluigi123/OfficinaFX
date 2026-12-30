// Officina Phaser - processor.
#pragma once

#include "PhaserEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::phaser
{
class PhaserProcessor : public core::OfxProcessor
{
public:
    PhaserProcessor();
    ~PhaserProcessor() override = default;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 3.0; }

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
    std::atomic<float> *notchesP, *minP, *maxP, *rateP, *syncP, *waveP, *depthP, *fbP, *invP, *fbDelayP, *fbDecayP,
        *fbDensityP, *lowCutP, *highCutP, *stereoP, *preP, *wetModeP, *mixP, *gainP, *pauseP, *monoP, *structureP, *stagesP;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhaserProcessor)
};
} // namespace ofx::phaser
