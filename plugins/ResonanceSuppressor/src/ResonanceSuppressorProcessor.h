#pragma once

#include "ResonanceSuppressorEngine.h"
#include "ResonanceSuppressorIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/SmoothedParam.h>

#include <atomic>
#include <vector>

namespace ofx::resonancesuppressor
{
class ResonanceSuppressorProcessor : public core::OfxProcessor
{
public:
    ResonanceSuppressorProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    const AnalyzerData& getAnalyzer() const noexcept { return analyzer; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Settings readSettings() const noexcept;

    std::atomic<float> *depthPtr, *sharpPtr, *selPtr, *attPtr, *relPtr, *lowPtr, *highPtr, *linkPtr, *monPtr, *mixPtr, *gainPtr, *notesPtr;

    // ---- audio thread
    double fs = 44100.0;
    Engine engine;
    std::vector<float> history[2]; ///< the input, to be delayed by the latency (dry path and Removed)
    int historyMask = 0, historyPos = 0, latency = 2048;
    dsp::SmoothedParam mixSmooth, gainSmooth, monitorSmooth;

    AnalyzerData analyzer;
    core::PresetManager presets;
};
} // namespace ofx::resonancesuppressor
