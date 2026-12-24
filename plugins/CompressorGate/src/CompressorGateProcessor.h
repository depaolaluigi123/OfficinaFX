// Officina Compressor Gate - processor.
#pragma once

#include "CompressorGateEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::compressorgate
{
class CompressorGateProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    CompressorGateProcessor();
    ~CompressorGateProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Latency reported to the host for the current lookahead setting. */
    int computeLatency() const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct Raw
    {
        std::atomic<float> *inGainL, *inGainR, *compOn, *threshold, *ratio, *knee, *attack, *release,
            *autoRelease, *makeup, *autoMakeup, *gateOn, *gateMode, *gateOpen, *gateClose, *gateRange,
            *expRatio, *gateAttack, *gateHold, *gateRelease, *filterMode, *filterType, *filterFreq, *filterQ,
            *listen, *scSource, *keyMode, *lookahead, *detector, *mix, *outGain, *mono;
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    Params readParams() const noexcept;

    Engine engine;
    Raw raw {};
    double currentSampleRate = 44100.0;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompressorGateProcessor)
};
} // namespace ofx::compressorgate
