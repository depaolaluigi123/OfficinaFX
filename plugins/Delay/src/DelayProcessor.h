// Officina Delay - processor.
#pragma once

#include "DelayEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::delay
{
class DelayProcessor : public core::OfxProcessor
{
public:
    DelayProcessor();
    ~DelayProcessor() override = default;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 8.0; }

    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Position (turns, 0..1) and recorded level of the tape / drum engines, for the editor. */
    float getMachinePhase() const noexcept { return engine.getMachinePhase(); }
    float getSurfaceLevel (int i) const noexcept { return engine.getSurfaceLevel (i); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct RawTap
    {
        std::atomic<float> *on, *time, *sync, *gain, *pan, *filter, *freq;
    };
    struct RawBand
    {
        std::atomic<float> *mute, *time, *sync, *feedback, *gain, *cross, *modRate, *modDepth;
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    Engine engine;
    Params params;
    std::atomic<float> *engineP, *timeP, *syncP, *feedbackP, *mixP, *outGainP, *hiPassP, *loPassP, *characterP,
        *modRateP, *modDepthP, *widthP, *phaseLP, *phaseRP, *freezeP, *duckP, *duckReleaseP, *offsetP, *snapP,
        *split1P, *split2P, *fbSourceP, *monoP, *reverseP, *diffusionP, *modOnP, *modMonoP, *drumRecordP;
    std::array<std::atomic<float>*, kNumHeads> headP {}, headLevelP {}, headPanP {};
    RawTap taps[kNumTaps + 1] {}; // the last one is the feedback tap
    RawBand bands[kNumBands] {};
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DelayProcessor)
};
} // namespace ofx::delay
