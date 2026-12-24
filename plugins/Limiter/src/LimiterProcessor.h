// Officina Limiter - processor.
#pragma once

#include "LimiterEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::limiter
{
class LimiterProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    LimiterProcessor();
    ~LimiterProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Latency reported to the host for the current settings. */
    int computeLatency() const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct Raw
    {
        std::atomic<float> *mode, *threshold, *ceiling, *linkFaders, *release, *autoRelease, *character, *truePeak,
            *softKnee, *enhance, *autoGain, *ditherBits, *ditherShape, *bandsN, *mono;
        std::atomic<float>* xover[4];
        std::atomic<float>* bandGain[5];
        std::atomic<float>* bandRelease[5];
        std::atomic<float>* bandPriority[5];
        std::atomic<float>* bandSolo[5];
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    Params readParams() const noexcept;

    Engine engine;
    Raw raw {};
    double currentSampleRate = 44100.0;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterProcessor)
};
} // namespace ofx::limiter
