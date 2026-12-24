#pragma once

#include "NoiseProfileReductionEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>
#include <memory>

namespace ofx::noiseprofilereduction
{
class NoiseProfileReductionProcessor : public core::OfxProcessor, private juce::Timer
{
public:
    NoiseProfileReductionProcessor();
    ~NoiseProfileReductionProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    void getStateInformation (juce::MemoryBlock& dest) override;
    void setStateInformation (const void* data, int size) override;

    // ---- for the GUI (message thread)
    /** Starts or stops learning, through the `learn` parameter. */
    void toggleLearn();
    /** Selects profile A if learning ended while a built-in profile was selected (normally a timer does it). */
    void finishPendingSelection() { timerCallback(); }
    bool isLearnOn() const noexcept { return learnArmed.load() && learnPtr->load() > 0.5f; }
    bool hasProfile (int slot) const noexcept { return slotValid[(size_t) slot].load(); }
    const AnalyzerData& getAnalyzer() const noexcept { return analyzer; }
    /** Reads the 24 points of the curve from the parameters (any thread). */
    void readCurve (CurveBand* bands) const noexcept;

    /** Writes / reads one learned profile as a small XML file. */
    bool saveProfile (int slot, const juce::File& file) const;
    bool loadProfile (int slot, const juce::File& file);

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static constexpr int kFade = 1024;

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void timerCallback() override;

    static juce::String encode (const Profile& p);
    static bool decode (const juce::String& text, double hzPerPoint, Profile& p);
    void putProfile (int slot, const Profile& p);

    Settings readSettings() const noexcept;
    void updateTables (const Settings& s) noexcept;
    void captureProfile() noexcept;
    void storeLearned() noexcept;
    void publish (int channel, const double* power, const double* gain, const Table& t) noexcept;

    std::atomic<float> *thrPtr, *redPtr, *attPtr, *relPtr, *shfPtr, *shgPtr, *shwPtr, *modePtr, *resPtr, *srcPtr, *learnPtr, *monPtr;
    std::atomic<float>* curvePtr[kCurvePoints][ids::kNumCurveParams] = {};

    // ---- learned profiles, shared between the threads (the audio thread only tries the lock)
    mutable juce::SpinLock slotLock;
    Profile slots[kNumSlots];
    std::array<std::atomic<bool>, kNumSlots> slotValid {};
    std::atomic<unsigned> slotVersion { 1 };
    std::atomic<bool> learnArmed { true };  ///< false after a state was restored with `learn` on
    std::atomic<bool> selectLearned { false }; ///< ask the message thread to select profile A

    // ---- audio thread
    double fs = 44100.0;
    Table tables[kNumRes];
    Engine engines[2][kNumRes];
    Learner learners[kNumRes];
    std::vector<float> history[2];
    int historyMask = 0, historyPos = 0, latency = 5120;
    int active = 1, incoming = -1, warmUp = 0, fade = 0;
    bool learning = false, learnedPending = false;
    int learnRes = 1, sinceCapture = 0, learnSlot = 0, forcedSource = -1, forcedOver = -1;
    Profile learned, current;
    Settings tableSettings;
    CurveGrid curveGrid;
    int sinceCurve = 0; ///< samples since the curve was last recomputed
    unsigned seenVersion = 0;
    int seenSource = -1, seenRes[2] = { -1, -1 };
    std::array<double, kPoints> pointIn {}, pointOut {};

    AnalyzerData analyzer;
    core::PresetManager presets;
};
} // namespace ofx::noiseprofilereduction
