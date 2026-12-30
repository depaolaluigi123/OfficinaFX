// OfficinaFX - Audio to MIDI: one note at a time (pitch detector plus attacks, legato, slides and bends). GPLv3.
#pragma once

#include <ofx/dsp/PitchDetector.h>
#include <ofx/dsp/PolyPitchDetector.h>

#include <array>

namespace ofx::a2m
{
/** Same event type and time line as the polyphonic tracker. */
class MonoNoteTracker
{
public:
    using NoteEvent = dsp::PolyPitchDetector::NoteEvent;

    struct Settings
    {
        double a4 = 440.0, gateDb = -60.0, releaseDb = 34.0, sensitivity = 0.5, retrigger = 0.5, wait = 0.05;
        int low = 38, high = 88;
        bool bend = false;
        double bendRange = 2.0;
    };

    void prepare (double sampleRate, bool bass);
    void reset() noexcept;
    void setSettings (const Settings& s) noexcept { settings = s; }

    /** Feeds one sample. True when the pitch was measured again (events may be waiting, hz() may have moved). */
    bool push (float x) noexcept;
    bool popEvent (NoteEvent& e) noexcept;

    bool sounding() const noexcept { return note >= 0; }
    int currentNote() const noexcept { return note; }
    float currentHz() const noexcept { return hz; }
    float currentLevel() const noexcept { return level; }
    /** How far behind the input the last measurement is (samples). */
    std::int64_t measurementDelay() const noexcept { return (std::int64_t) (detector.getAnalysisDelaySeconds() * fs); }
    /** Deviation of the sounding note from its MIDI pitch, in semitones. */
    float deviation() const noexcept { return offset; }

private:
    void measure() noexcept;
    void start (int midi, std::int64_t at, float cents) noexcept;
    void stop (std::int64_t at) noexcept;

    dsp::PitchDetector detector;
    Settings settings;
    double fs = 48000.0;
    std::int64_t count = 0;

    // attacks: energy of the differentiated signal in 2 ms blocks
    int blockLen = 96, blockFill = 0;
    double blockEnergy = 0.0, blockPower = 0.0, previous = 0.0;
    std::array<double, 16> past {};
    std::array<double, 16> power {};
    int pastPos = 0;
    std::int64_t attack = -1, attackUsed = -1;
    float attackPeak = 0.0f;

    int note = -1;
    float hz = 0.0f, level = 0.0f, peak = 0.0f, offset = 0.0f, lastPitch = 0.0f;
    std::int64_t noteStart = 0, changeAt = 0, lowSince = -1;
    int candidate = -1, candidateCount = 0;

    std::array<NoteEvent, 16> queue {};
    int qRead = 0, qWrite = 0;
};
} // namespace ofx::a2m
