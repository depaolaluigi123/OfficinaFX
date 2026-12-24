#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/LoudnessMeter.h>
#include <ofx/dsp/TruePeakDetector.h>

#include <array>
#include <atomic>
#include <vector>

namespace ofx::loudnessmeter
{
struct LoudnessMeterValues
{
    float momentary = -120.0f, shortTerm = -120.0f, integrated = -120.0f, range = 0.0f, truePeakDb = -120.0f;
    float barL = -120.0f, barR = -120.0f; ///< PPM-style bars, dBFS
    int overs = 0;
};

/** Loudness meter (ITU-R BS.1770 / EBU R128 style). The audio is delayed by a fixed lookahead (the reported latency)
    and otherwise unchanged, unless the true-peak limiter is enabled. */
class LoudnessMeterProcessor : public core::OfxProcessor
{
public:
    static constexpr int kHistory = 3600; ///< one point per second

    LoudnessMeterProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    LoudnessMeterValues getValues() const noexcept;
    /** Copies the history (oldest first) into the vectors; returns the count. GUI thread. */
    int copyHistory (std::vector<float>& momentary, std::vector<float>& shortTerm) const;
    /** Restarts the integration, loudness range, true-peak maximum, history and overload counter (next block). */
    void requestReset() noexcept { resetRequested.store (true); }
    int getLookaheadSamples() const noexcept { return lookahead; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void resetMeasurement() noexcept;
    void publish() noexcept;

    std::atomic<float> *integrationParam, *followParam, *channelsParam, *inputGainParam, *limiterParam, *ceilingParam,
        *hpOnParam, *hpFreqParam, *lpOnParam, *lpFreqParam, *meterModeParam;

    double fs = 44100.0;
    dsp::LoudnessMeter meter;

    // limiter (always running, so the latency is constant)
    int lookahead = 0, window = 1;
    std::vector<float> delayBuf[2];
    int delayMask = 0, delayPos = 0;
    std::vector<float> needRing, minRing; // required gains / their running minima
    int needPos = 0, minPos = 0;
    std::array<dsp::TruePeakDetector, 2> limiterDetector, outDetector;
    double gainState = 1.0, releaseCoeff = 0.99;

    // measurement filters
    dsp::Biquad hp[2], lp[2];
    float hpCache = -1.0f, lpCache = -1.0f;

    // bars
    double barEnv[2] = { 0.0, 0.0 }, barAttack = 0.9, barRelease = 0.9999;
    bool inOver = false;
    int overCount = 0;
    double maxTruePeak = 0.0;

    // transport / integration
    int lastIntegration = 0;
    bool lastPlaying = true, havePlayState = false;
    std::atomic<bool> resetRequested { false };
    int sinceHistory = 0, sincePublish = 0;

    // published
    std::atomic<float> pMomentary { -120.0f }, pShort { -120.0f }, pIntegrated { -120.0f }, pRange { 0.0f }, pTruePeak { -120.0f },
        pBarL { -120.0f }, pBarR { -120.0f };
    std::atomic<int> pOvers { 0 };
    std::vector<float> histMomentary, histShort;
    std::atomic<int> histCount { 0 };

    core::PresetManager presets;
};
} // namespace ofx::loudnessmeter
