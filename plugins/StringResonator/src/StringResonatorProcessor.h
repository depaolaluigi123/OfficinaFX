#pragma once

#include "StringResonatorDsp.h"
#include "StringResonatorIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace ofx::stringresonator
{
/** Six tuned feedback delay lines (see SPEC.md). Latency 0. Control rate: every kTick samples on an absolute
    sample grid, so the result does not depend on the block size. */
class StringResonatorProcessor : public core::OfxProcessor
{
public:
    StringResonatorProcessor();

    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Note shown for string k (0-based): the note it is tuned to now (before the detune), and whether it sounds. */
    int getVoiceNote (int k) const noexcept { return shownNote[(size_t) k].load (std::memory_order_relaxed); }
    bool isVoiceActive (int k) const noexcept { return shownActive[(size_t) k].load (std::memory_order_relaxed); }

    static juce::String noteName (int note);

    static constexpr int kTick = 16;
    static constexpr int kMaxEvents = 64;

protected:
    void processMidi (const juce::MidiBuffer& midi) noexcept override;
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    struct Params
    {
        int mode = 0, chord = 3, polarity = 0;
        bool midi = false, mono = false;
        double root = 45, note[kVoices] = {}, levelDb[kVoices] = {}, pan[kVoices] = {};
        double decay = 2, brightness = 0.6, detuneCents = 4, lowCut = 60, mix = 0.4, outGain = 1;
    };

    struct Voice
    {
        TunedLine line[2];
        LoopDesign design;
        double noteCur = 69.0;            ///< semitones, glides to the target
        bool wasActive = false, clean = true;
        double gPrev[3] = {}, gNext[3] = {}; ///< left gain, right gain, input gate: linear ramp over one tick
        double gateS = 1.0;
        double inGain = 1.0;
        double peak = 0.0;
    };

    struct Slot
    {
        int note = -1;
        bool held = false;
        std::uint64_t stamp = 0;
    };
    struct Event
    {
        int pos = 0, type = 0, note = 0; ///< type 0 on, 1 off, 2 all notes off, 3 all sound off
    };

    void readParams() noexcept;
    void applyEvent (const Event& e) noexcept;
    void tick() noexcept;
    void processSamples (float* left, float* right, int len) noexcept;
    void resetDsp() noexcept;
    void resetLines() noexcept;
    double chordNote (int v) const noexcept;

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pChord = nullptr;
    std::atomic<float>* pRoot = nullptr;
    std::atomic<float>* pMidi = nullptr;
    std::atomic<float>* pDecay = nullptr;
    std::atomic<float>* pBrightness = nullptr;
    std::atomic<float>* pDetune = nullptr;
    std::atomic<float>* pPolarity = nullptr;
    std::atomic<float>* pLowCut = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutGain = nullptr;
    std::atomic<float>* pNote[kVoices] = {};
    std::atomic<float>* pLevel[kVoices] = {};
    std::atomic<float>* pPan[kVoices] = {};

    // configuration
    double fs = 44100.0;
    bool prepared = false;
    double aGlide = 0.1, aParam = 0.1, aGain = 0.1, aGate = 0.1, polStep = 0.01;

    // state (audio thread)
    Params P;
    std::array<Voice, kVoices> voice;
    dsp::Biquad excHp[2], excLp[2], lowCut[2];
    bool monoState = false;
    bool needSnap = true;
    int tickPhase = 0;
    double decayS = 0.0, brightS = 0.6, exS = 1.0, lowCutS = 0.0, lowCutCoefLog = -1.0e9;
    double pBright = 0.3, decayE = 2.0;
    double excLpCoefHz = -1.0;

    // polarity switch: wet gate down, swap, up
    bool negCur = false;
    int polPhase = 0; // 0 idle, 1 fading down, 2 fading up, 3 held at zero until the next tick
    double polGate = 1.0;

    juce::SmoothedValue<double> sMix, sOut;

    // MIDI
    std::array<Slot, kVoices> slots;
    std::uint64_t slotStamp = 0;
    Event events[kMaxEvents];
    int numEvents = 0, nextEvent = 0;

    std::array<std::atomic<int>, kVoices> shownNote {};
    std::array<std::atomic<bool>, kVoices> shownActive {};

    double peakIn[2] = { 0.0, 0.0 }, peakOut[2] = { 0.0, 0.0 };

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StringResonatorProcessor)
};
} // namespace ofx::stringresonator
