#pragma once

#include <ofx/dsp/EqKit.h>
#include "PassiveEQDsp.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::passiveeq
{
class PassiveEQProcessor : public core::OfxProcessor
{
public:
    PassiveEQProcessor();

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
    std::atomic<float>* get (const char* id) const { return apvts.getRawParameterValue (id); }

    std::atomic<float> *sectionP, *lowFreqP, *lowBoostP, *lowAttenP, *highFreqP, *highBoostP, *bandwidthP, *highAttenFreqP,
        *highAttenP, *lmFreqP, *lmPeakP, *midFreqP, *midDipP, *hmFreqP, *hmPeakP, *tubeP, *gainP, *inOnP;
    std::atomic<double> sampleRateValue { 44100.0 };

    double fs = 44100.0, gainCur = 1.0, eqMix = 1.0, smooth = 0.002;
    eqkit::Stage stage[2][kStages];
    eqkit::Saturator sat;

    core::PresetManager presets;
};
} // namespace ofx::passiveeq
