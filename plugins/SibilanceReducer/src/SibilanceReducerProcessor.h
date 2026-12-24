// Officina Sibilance Reducer - processor.
#pragma once

#include "SibilanceReducerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::sibilancereducer
{
class SibilanceReducerProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    SibilanceReducerProcessor();
    ~SibilanceReducerProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Latency reported to the host for the current look-ahead setting. */
    int computeLatency() const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct Raw
    {
        std::atomic<float> *detLow, *detHigh, *suppLow, *suppHigh, *linkBands, *mode, *filterShape, *threshold,
            *autoThreshold, *ratio, *range, *attack, *release, *lookahead, *listen, *mix, *outGain, *mono;
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    Params readParams() const noexcept;

    Engine engine;
    Raw raw {};
    double currentSampleRate = 44100.0;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SibilanceReducerProcessor)
};
} // namespace ofx::sibilancereducer
