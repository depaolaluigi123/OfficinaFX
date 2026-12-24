#pragma once

#include "TapeSimEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <vector>

namespace ofx::tapesim
{
class TapeSimProcessor : public core::OfxProcessor
{
public:
    TapeSimProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    double getTailLengthSeconds() const override { return 2.5; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    struct Raw
    {
        std::atomic<float> *machine, *speed, *tapeType, *inputLevel, *outputLevel, *linkIO, *bias, *saturation, *headroom,
            *preEmphasis, *headBump, *hiss, *asperity, *crosstalk, *wowDepth, *wowRate, *flutterDepth, *flutterRate,
            *motorQuality, *headQuality, *tapeQuality, *outClip, *delayMode, *delayTimeL, *delayTimeR, *delaySync,
            *delayFeedback, *delayHP, *delayLP, *delayWet;
        std::atomic<float>* headLevel[kNumHeads];
        std::atomic<float>* headPan[kNumHeads];
        std::atomic<float>* headDistance[kNumHeads];
    } raw {};

    TapeSimEngine engine;
    core::PresetManager presets;
};
} // namespace ofx::tapesim
