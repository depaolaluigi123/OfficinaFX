#pragma once

#include "PitchShifterIds.h"
#include "PvShifter.h"
#include "ScaleFollower.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/PitchShifter.h>

#include <array>
#include <atomic>

namespace ofx::pitchshifter
{
class PitchShifterProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    PitchShifterProcessor();
    ~PitchShifterProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Message thread only (editor timer): applies a latency change requested from another thread. */
    void applyPendingLatency();

    /** The interval (semitones, without cents) that is sounding: 0 = the Shift knob, 1..6 = the voices. */
    int getSoundingInterval (int slot) const noexcept { return sounding[(size_t) slot].load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;

    /** One shifter of either flavour; both are prepared so that quality can change without allocation. */
    struct Shifter
    {
        dsp::PitchShifter gran;
        PvShifter pv;
        void reset() noexcept { gran.reset(); pv.reset(); }
        float run (float x, bool hq) noexcept { return hq ? pv.process (x) : gran.process (x); }
    };
    struct Voice
    {
        Shifter sh;
        dsp::FractionalDelay line;
        float gL = 0, gR = 0, tL = 0, tR = 0;
        double delaySm = 1.0;
        bool active = false;
        float a1 = 0, a2 = 0, t1 = 0, t2 = 0; // animation state (smoothed random values)
        int countdown = 0;
        uint32_t rng = 1;
    };

    void resetAll() noexcept;
    int latencyFor (int quality) const noexcept { return quality == kHighQuality ? latencyHq : latencyLow; }
    static float nextRandom (uint32_t& s) noexcept
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (s & 0xffffff) * (2.0f / 16777216.0f) - 1.0f;
    }

    std::atomic<float>* pMode = nullptr; std::atomic<float>* pQuality = nullptr; std::atomic<float>* pFormant = nullptr;
    std::atomic<float>* pFormantShift = nullptr; std::atomic<float>* pSemis = nullptr; std::atomic<float>* pCents = nullptr;
    std::atomic<float>* pMix = nullptr; std::atomic<float>* pDirect = nullptr; std::atomic<float>* pDirectLevel = nullptr;
    std::atomic<float>* pDirectPan = nullptr; std::atomic<float>* pDirectDelay = nullptr; std::atomic<float>* pAnimation = nullptr;
    std::atomic<float>* pLink = nullptr; std::atomic<float>* pOutGain = nullptr;
    std::array<std::array<std::atomic<float>*, ids::kVoiceFields>, ids::kVoices> pVoice {};

    double fs = 44100.0;
    int latencyHq = 2048, latencyLow = 1024, curQuality = kHighQuality, curMode = kShift;
    std::atomic<int> pendingLatency { -1 };
    std::array<Shifter, 2> shift;
    std::array<Voice, ids::kVoices> voices;
    std::array<dsp::FractionalDelay, 2> dryLine;
    float directL = 0, directR = 0, mixSm = 0, outSm = 1;
    double dryDelaySm = 0.0;

    std::atomic<float>* pFollow = nullptr; std::atomic<float>* pKey = nullptr; std::atomic<float>* pScale = nullptr;
    NoteTracker tracker;
    std::array<Glide, 1 + ids::kVoices> glide; // 0 = Shift, then the voices
    std::array<std::atomic<int>, 1 + ids::kVoices> sounding {};
    bool following = false, snapGlide = true;
    int ctl = 0;

    core::PresetManager presets;
};
} // namespace ofx::pitchshifter
