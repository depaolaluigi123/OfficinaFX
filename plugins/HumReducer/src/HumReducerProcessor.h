#pragma once

#include "HumReducerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::humreducer
{
class HumReducerProcessor : public core::OfxProcessor
{
public:
    HumReducerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    float val (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    std::atomic<float> *frequency, *autoFreq, *harmonics, *gain[8], *slope, *q, *even, *type, *hpfOn, *hpfFreq,
        *hpfSlope, *sens, *tone, *listen, *inGain, *outGain;
    HumChannel channels[2];
    HumTracker tracker;
    double fs = 44100.0, f0 = 50.0, lastInDb = 0.0, lastOutDb = 0.0;
    core::PresetManager presets;
};
} // namespace ofx::humreducer
