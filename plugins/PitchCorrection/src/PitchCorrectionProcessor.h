#pragma once

#include "PitchCorrectionEngine.h"
#include "PitchCorrectionIds.h"
#include "PitchCorrectionTarget.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/PitchDetector.h>

#include <array>
#include <atomic>

namespace ofx::pitchcorrection
{
/** Automatic pitch correction: pitch detector, note logic and a pitch-synchronous resynthesis (PitchCorrectionEngine.h).
    Latency is constant: round (0.025 * sample rate). */
class PitchCorrectionProcessor : public core::OfxProcessor
{
public:
    PitchCorrectionProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return true; }
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Snapshot for the display (any thread): pitches are MIDI note numbers (< 0 = nothing). */
    struct Reading
    {
        float detected = -1.0f, corrected = -1.0f;
        int target = -1;
    };
    Reading getReading() const noexcept
    {
        return { detMidi.load (std::memory_order_relaxed), corMidi.load (std::memory_order_relaxed),
                 targetNote.load (std::memory_order_relaxed) };
    }

    static void rangeLimits (int range, double& minHz, double& maxHz) noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;
    void processMidi (const juce::MidiBuffer& midi) noexcept override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void readParams() noexcept;
    void selectRange (int r) noexcept;
    void resetAll() noexcept;

    struct Event
    {
        int offset, note;
        bool on;
    };

    std::atomic<float>* pSpeed = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pHumanize = nullptr;
    std::atomic<float>* pVibrato = nullptr;
    std::atomic<float>* pRange = nullptr;
    std::atomic<float>* pFormant = nullptr;
    std::atomic<float>* pTranspose = nullptr;
    std::atomic<float>* pReference = nullptr;
    std::atomic<float>* pMidi = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pKey = nullptr;
    std::atomic<float>* pScale = nullptr;
    std::atomic<float>* pCustom[12] = {};

    double fs = 44100.0, smoothCoef = 0.001, analysisDelay = 0.0;
    ofx::dsp::PitchDetector detectors[kNumRanges];
    int curRange = -1;
    PsolaEngine engine;
    PitchCorrectionLogic logic;
    LogicParams lp;
    double mixCur = 1.0, gainCur = 1.0, mixTgt = 1.0, gainTgt = 1.0;
    bool monoState = false;

    std::array<Event, 64> events {};
    void applyEvent (const Event& e) noexcept;
    int numEvents = 0;
    int held[16] = {};
    int numHeld = 0;

    std::atomic<float> detMidi { -1.0f }, corMidi { -1.0f };
    std::atomic<int> targetNote { -1 };

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchCorrectionProcessor)
};
} // namespace ofx::pitchcorrection
