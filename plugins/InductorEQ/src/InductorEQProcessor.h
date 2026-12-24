#pragma once

#include <ofx/dsp/EqKit.h>
#include "InductorEQDsp.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::inductoreq
{
class InductorEQProcessor : public core::OfxProcessor
{
public:
    InductorEQProcessor();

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

    std::atomic<float> *modelP, *driveP, *preampOnP, *phaseP, *inP, *outP, *noiseP, *stereoP;
    std::atomic<float> *hpf3P, *lf3FreqP, *lf3GainP, *mf3FreqP, *mf3GainP, *hf3GainP;
    std::atomic<float> *hpf4P, *lf4FreqP, *lf4GainP, *lmfFreqP, *lmfGainP, *lmfQP, *hmfFreqP, *hmfGainP, *hmfQP, *hf4GainP, *lpf4P;
    std::atomic<float> *mFreqP[3], *mGainP[3], *mGainBP[3], *mWidthP[3], *mBellP[3];
    std::atomic<float> *tlFreqP, *tlBoostP, *tlCutP, *tmFreqP, *tmGainP, *thFreqP, *thGainP;
    std::atomic<double> sampleRateValue { 44100.0 };

    double fs = 44100.0, inCur = 1.0, outCur = 1.0, smooth = 0.002;
    int lastModel = -1;
    eqkit::Stage stage[2][kStages];
    eqkit::Saturator sat;
    eqkit::Hiss hiss[2];

    core::PresetManager presets;
};
} // namespace ofx::inductoreq
