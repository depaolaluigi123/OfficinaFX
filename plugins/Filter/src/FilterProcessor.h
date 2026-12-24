#pragma once

#include "FilterDsp.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <array>
#include <atomic>

namespace ofx::filter
{
class FilterProcessor : public core::OfxProcessor
{
public:
    FilterProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Values published for the GUI and the tests (channel 0 / 1). */
    float getModulatedCutoff (int ch = 0) const noexcept { return modCutoff[(size_t) ch].load(); }
    float getModulatedResonance() const noexcept { return modRes.load(); }
    int getCurrentStep() const noexcept { return curStep.load(); }
    double getCurrentSampleRate() const noexcept { return sampleRateValue.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void resetDsp() noexcept;
    std::atomic<float>* get (const char* id) const { return apvts.getRawParameterValue (id); }
    double delayStep (int channel, double v) noexcept;
    double lfoValue (int shape, double phase) const noexcept;

    struct Utility
    {
        Svf hp, lp;
        bool hpOn = false, lpOn = false;
    };

    std::atomic<float> *typeP, *slopeP, *cutoffP, *resP, *driveP, *crushP, *lfoAmtP, *seqAmtP, *envAmtP, *lfoResP, *seqResP,
        *envResP, *lfoRateP, *lfoSyncP, *lfoDivP, *lfoShapeP, *stereoPhaseP, *seqStepsP, *seqRateP, *seqSwingP, *seqSmoothP,
        *envAttackP, *envReleaseP, *envSensP, *delayOnP, *delaySyncP, *delayTimeP, *delayDivP, *delayFbP, *delayMixP, *routeP,
        *mixP, *outGainP, *hpfLP, *hpfRP, *lpfLP, *lpfRP, *linkP;
    std::array<std::atomic<float>*, 16> stepP {};

    std::array<std::atomic<float>, 2> modCutoff;
    std::atomic<float> modRes { 0.0f };
    std::atomic<int> curStep { 0 };
    std::atomic<double> sampleRateValue { 44100.0 };

    double fs = 44100.0;
    int tick = 0;
    ChannelFilter filter[2];
    Utility util[2];
    ofx::dsp::FractionalDelay delay[2];
    double delaySamples = 4410.0, cutoffSmooth = 1000.0, resSmooth = 0.0, seqSmoothed = 0.0, env = 0.0, envDetect = 0.0;
    double freePpq = 0.0, lfoPhaseFree = 0.0, gainCur = 1.0, fbSm = 0.0, dmixSm = 0.0;
    double sh[2] = { 0.0, 0.0 };
    long long lastCycle[2] = { -1, -1 };
    ChannelFilter::Params fp[2];

    core::PresetManager presets;
};
} // namespace ofx::filter
