#pragma once

#include "TunerNotes.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/PitchDetector.h>

#include <atomic>
#include <cstdint>

namespace ofx::tuner
{
/** Tuner: the audio passes untouched (bit exact, latency 0); only `mute` (10 ms fade) and the suite `mono` switch change it.
    A pitch detector listens to (L+R)/2 (to the louder channel if the two cancel); its results go through a median of the
    last 5 voiced ones and a light smoothing, and are published as a Reading. */
class TunerProcessor : public core::OfxProcessor
{
public:
    /** What the tuner shows. `cents` is relative to `midiNote`: the nearest semitone, or the nearest string
        (with the transposition applied) for the instrument tunings, where stringIndex is the index in the tuning
        (-1 when chromatic). `hz` is the smoothed detected frequency. */
    struct Reading
    {
        bool active = false;
        int midiNote = 0;
        double cents = 0.0;
        double hz = 0.0;
        int stringIndex = -1;
    };

    TunerProcessor();
    ~TunerProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Lock-free, any thread. */
    Reading getReading() const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    void onResult() noexcept;
    void clearHistory() noexcept;
    void publish (bool active) noexcept;

    std::atomic<float>* pReference = nullptr;
    std::atomic<float>* pTuning = nullptr;
    std::atomic<float>* pTranspose = nullptr;
    std::atomic<float>* pMute = nullptr;

    dsp::PitchDetector detector;
    double fs = 44100.0;

    // audio-thread state
    double eL = 0.0, eR = 0.0, eMid = 0.0, energyCoef = 0.001;
    bool useLouder = false;
    double muteGain = 1.0, muteStep = 0.01;
    double peakIn[2] = { 0.0, 0.0 }, peakOut[2] = { 0.0, 0.0 };

    std::int64_t clock = 0, lastVoiced = 0, holdSamples = 44100;
    double history[5] = {};
    int historyCount = 0, historyPos = 0;
    double smoothed = 0.0; // log2 of the frequency
    bool hasSmoothed = false, active = false;
    double smoothCoef = 0.3;

    // lock-free publication (sequence lock)
    std::atomic<unsigned> seq { 0 };
    std::atomic<bool> rActive { false };
    std::atomic<int> rNote { 0 }, rString { -1 };
    std::atomic<double> rCents { 0.0 }, rHz { 0.0 };
    std::atomic<std::uint32_t> stamp { 0 };

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunerProcessor)
};
} // namespace ofx::tuner
