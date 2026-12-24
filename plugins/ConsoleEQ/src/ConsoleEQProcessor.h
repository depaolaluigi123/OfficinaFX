#pragma once

#include "ConsoleEQDsp.h"
#include <ofx/dsp/EqKit.h>

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::consoleeq
{
class ConsoleEQProcessor : public core::OfxProcessor
{
public:
    ConsoleEQProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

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

    std::atomic<float> *flavourP, *hpfP, *lpfP, *lfGainP, *lfFreqP, *lfBellP, *lmfGainP, *lmfFreqP, *lmfQP, *lmfDivP,
        *hmfGainP, *hmfFreqP, *hmfQP, *hmfMulP, *hfGainP, *hfFreqP, *hfBellP, *eqInP, *phaseP, *outP, *analogP;
    std::atomic<double> sampleRateValue { 44100.0 };

    double fs = 44100.0, outCur = 1.0, eqMix = 1.0, outSmooth = 0.002;
    eqkit::Stage stage[2][kStages];
    eqkit::Saturator sat;

    core::PresetManager presets;
};
} // namespace ofx::consoleeq
