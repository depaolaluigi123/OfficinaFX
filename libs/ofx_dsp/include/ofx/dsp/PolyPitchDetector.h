// OfficinaFX - streaming polyphonic note tracker for plucked strings (guitar, bass), no JUCE. GPLv3.
#pragma once

#include <cstdint>
#include <memory>

namespace ofx::dsp
{
/** Causal polyphonic note tracker.

    The input is pushed in blocks of any size; note starts and ends are read from a fixed-size event queue
    (the result does not depend on the block size). Every event carries the position of the true onset or end
    on the input time line (samples pushed since prepare() or reset()), at most latencySamples() in the past.

    Threads: prepare() allocates; everything else is real-time safe and belongs to one thread. */
class PolyPitchDetector
{
public:
    enum class Instrument { Guitar, Bass };

    static constexpr int kMaxNotes = 6;

    struct Config
    {
        Instrument instrument = Instrument::Guitar; ///< Guitar: MIDI notes 38..88, Bass: 26..67
        int maxNotes = 6;                           ///< notes sounding at once, 1..6 (4 is natural for a bass)
        double sensitivity = 0.5;                   ///< 0..1: higher finds softer notes and more ghosts
        double lookAheadSeconds = 0.05;             ///< time listened after an attack before naming it, 0.01..0.45; from 0.15 on
        ///< the note is decided early and looked at a second time before it is let out
    };

    struct NoteEvent
    {
        bool on = false;
        int note = 0;             ///< MIDI note number
        float velocity = 0.0f;    ///< 0..1 (note on: from the strength of the attack)
        float cents = 0.0f;       ///< deviation from equal temperament (A4 = tuning) at the start
        std::int64_t sample = 0;  ///< true onset / end position on the input time line
    };

    struct ActiveNote
    {
        int note = 0;
        float level = 0.0f;      ///< linear amplitude from the energy of the note's own partials
        float hz = 0.0f;         ///< refined frequency
        float confidence = 0.0f; ///< 0..1
    };

    /** The notes sounding now, lowest first. Valid until the next call that changes the detector. */
    struct Notes
    {
        const ActiveNote* first = nullptr;
        int count = 0;
        const ActiveNote* begin() const noexcept { return first; }
        const ActiveNote* end() const noexcept { return first + count; }
        int size() const noexcept { return count; }
        bool empty() const noexcept { return count == 0; }
        const ActiveNote& operator[] (int i) const noexcept { return first[i]; }
    };

    PolyPitchDetector();
    ~PolyPitchDetector();
    PolyPitchDetector (PolyPitchDetector&&) noexcept;
    PolyPitchDetector& operator= (PolyPitchDetector&&) noexcept;

    /** Allocates everything; not real-time safe. */
    void prepare (double sampleRate, const Config& config);

    /** Forgets the audio, the sounding notes and the queued events (no note offs are queued). */
    void reset() noexcept;

    // Real-time safe settings.
    void setSensitivity (double zeroToOne) noexcept;
    void setLookAheadSeconds (double seconds) noexcept;
    void setMaxNotes (int notes) noexcept;
    void setNoteRange (int lowest, int highest) noexcept;  ///< clipped to the range of the instrument
    void setGateDb (double dBFs) noexcept;                 ///< nothing starts below this input level (default -60)
    void setRetriggerSensitivity (double zeroToOne) noexcept; ///< repeated plucks of a ringing note (default 0.5)
    void setReleaseDb (double dB) noexcept;                ///< a note ends this far below its peak (default 34)
    void setTuningA4 (double hz) noexcept;                 ///< reference for note numbers and cents (default 440)

    void push (const float* mono, int numSamples) noexcept;

    /** Takes the oldest queued event; false if there is none. */
    bool popEvent (NoteEvent& event) noexcept;

    Notes notes() const noexcept;

    /** The most by which an event can come after its `sample` (with the present look-ahead). */
    int latencySamples() const noexcept;

    /** The same for a given look-ahead, without changing anything. */
    int latencySamplesFor (double lookAheadSeconds) const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace ofx::dsp
