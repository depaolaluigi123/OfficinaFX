#pragma once

#include "PreampDsp.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/AlignedOversampler.h>
#include <ofx/dsp/Biquad.h>

#include <atomic>
#include <cstdint>
#include <vector>

namespace ofx::preamp
{
/** Studio preamplifier colour with one density knob (`color`) and five characters (`style`).

    Per channel: sanitise, mono sum, high-pass (optional), input gain, colour stage, voicing EQ, drift gain, match gain,
    output gain, safety limit. The colour stage only computes the difference d = c (s (e) - e), e = PRE (x), at the
    oversampled rate, and adds POST (d) to the delayed input (POST is the exact inverse of PRE): at colour 0 the
    plugin is an exact delay. Latency follows the `quality` choice (oversampling 1x / 2x / 4x).
    A 32 bit seed per instance (property "driftSeed" of the state) fixes the small channel and instance differences. */
class PreampProcessor : public core::OfxProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::Timer
{
public:
    PreampProcessor();
    ~PreampProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Message thread only. The seed is part of the saved state and is not touched by presets. */
    std::uint32_t getDriftSeed() const noexcept { return driftSeed.load(); }
    void setDriftSeed (std::uint32_t seed);

    /** Latency (samples) the plugin reports for a quality index (valid after prepareToPlay). */
    int getLatencyFor (int quality) const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct Channel
    {
        dsp::Biquad hp, pre, post, voice[3];
        bool voiceOn[3] = { false, false, false };
        double dcX = 0.0, dcY = 0.0;
        double gd = 1.0, gdTgt = 1.0; ///< drift gain offset (linear) and its target

        void resetStates() noexcept
        {
            hp.reset();
            pre.reset();
            resetColour();
        }
        void resetColour() noexcept
        {
            post.reset();
            for (auto& v : voice)
                v.reset();
            dcX = dcY = 0.0;
        }
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    void timerCallback() override; // message thread: applies a latency change requested off-thread
    void syncSeedFromState();

    void readParams() noexcept;
    bool isMoving() const noexcept;
    void processChunk (float* left, float* right, int len) noexcept;
    void refreshCoefs (double c0, double fac) noexcept;
    void switchTo (int style, int quality) noexcept;
    void resetAll() noexcept;
    void runShape (float* data, const double* cc, int numBase, int factor) const noexcept;

    static constexpr int kSubBlock = 32;

    // parameters
    std::atomic<float>* pInput = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pColor = nullptr;
    std::atomic<float>* pStyle = nullptr;
    std::atomic<float>* pHighPass = nullptr;
    std::atomic<float>* pMatch = nullptr;
    std::atomic<float>* pDrift = nullptr;
    std::atomic<float>* pQuality = nullptr;

    // configuration (prepareDsp)
    double fs = 44100.0;
    int maxBlock = 0;
    double dcCoef = 0.999, cStep = 0.001, fadeStep = 0.01, hpStep = 0.01;
    dsp::AlignedOversampler os[kNumQualities];
    std::atomic<int> latencyTable[kNumQualities];
    std::atomic<int> pendingLatency { -1 };

    // audio-thread state
    Channel chan[2];
    int nProc = 2;
    bool monoState = false;
    int latency = 0, ringSize = 0, ringMask = 0, ringPos = 0;
    std::vector<double> ring[2], xin[2], yv[2], ccArr[2];
    std::vector<double> cArr, fArr;
    juce::AudioBuffer<float> eBuf;

    juce::SmoothedValue<double> sIn, sOut, sMatch;

    // colour amount, style / quality switching
    double cCur = 0.0, cTgt = 0.0, driftAmt = 0.0;
    int tgtStyle = kMidForward, tgtQuality = kQuality2x, curStyle = kMidForward, curQuality = kQuality2x;
    double fade = 1.0;
    int fadeMode = 0; // 0 idle, 1 fading down / holding at zero, 2 fading up
    int holdLeft = 0, idleCountdown = 0;
    bool wasIdle = false;
    bool coefDirty = true;
    double coefC = -1.0, coefDrift = -1.0;

    // high-pass
    double hpMix = 0.0, hpFreqCur = 15.0, hpFreqTgt = 15.0, hpCoefFreq = -1.0;
    bool hpOnTgt = false, hpRunning = false;

    // match level
    bool matchOn = false, matchWasOn = false;
    double refAvg = 0.0, measAvg = 0.0, matchAge = 0.0, matchTgt = 1.0;

    // drift
    std::atomic<std::uint32_t> driftSeed { 0u };
    std::uint32_t seedUsed = 0u;
    DriftValues driftVals[2];
    bool snapDrift = true;

    double peakIn[2] = { 0.0, 0.0 }, peakOut[2] = { 0.0, 0.0 };

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PreampProcessor)
};
} // namespace ofx::preamp
