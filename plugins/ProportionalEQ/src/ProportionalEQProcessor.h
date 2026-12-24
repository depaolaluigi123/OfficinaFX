#pragma once

#include <ofx/dsp/EqKit.h>
#include "ProportionalEQDsp.h"
#include "ProportionalEQIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::proportionaleq
{
class ProportionalEQProcessor : public core::OfxProcessor
{
public:
    ProportionalEQProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Current host parameters (any thread). */
    void readSettings (Settings& s) const noexcept;
    double getCurrentSampleRate() const noexcept { return sampleRateValue.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static constexpr int kChunk = 32;

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void resetDsp() noexcept;

    std::atomic<float> *layoutP = nullptr, *steppedP = nullptr, *limitP = nullptr, *polarityP = nullptr,
                       *analogP = nullptr, *outP = nullptr, *inOnP = nullptr;
    std::atomic<float>* idxP[2][4] = {};
    std::atomic<float>* gainP[2][4] = {};
    std::atomic<float>* peakP[2][4] = {};
    std::atomic<float>* grP[10] = {};
    std::atomic<double> sampleRateValue { 44100.0 };

    double fs = 44100.0, outCur = 1.0, eqMix = 1.0, outSmooth = 0.002;
    eqkit::Stage stage[2][kStages];
    eqkit::Saturator sat;

    core::PresetManager presets;
};
} // namespace ofx::proportionaleq
