// Note arithmetic of the tuner: tunings, nearest string, note names. No state.
#pragma once

#include "TunerIds.h"

#include <ofx/core/Translations.h>

#include <algorithm>
#include <cmath>

namespace ofx::tuner
{
struct TuningInfo
{
    int count;
    int notes[6]; ///< MIDI note numbers in the order the strings are listed (not necessarily ascending)
};

inline const TuningInfo& getTuning (int tuning) noexcept
{
    static const TuningInfo table[kNumTunings] = {
        { 0, { 0, 0, 0, 0, 0, 0 } },
        { 6, { 40, 45, 50, 55, 59, 64 } }, // E2 A2 D3 G3 B3 E4
        { 6, { 38, 45, 50, 55, 59, 64 } }, // D2 A2 D3 G3 B3 E4
        { 4, { 28, 33, 38, 43, 0, 0 } },   // E1 A1 D2 G2
        { 5, { 23, 28, 33, 38, 43, 0 } },  // B0 E1 A1 D2 G2
        { 4, { 67, 60, 64, 69, 0, 0 } },   // G4 C4 E4 A4 (re-entrant)
    };
    return table[std::clamp (tuning, 0, (int) kNumTunings - 1)];
}

/** Fractional MIDI pitch of a frequency (69 = reference). */
inline double hzToMidi (double hz, double reference) noexcept
{
    return 69.0 + 12.0 * std::log2 (hz / reference);
}

inline double midiToHz (double midi, double reference) noexcept
{
    return reference * std::pow (2.0, (midi - 69.0) / 12.0);
}

struct Target
{
    int midiNote = 0;
    int stringIndex = -1;
    double cents = 0.0; ///< signed distance of the pitch from the target, in cents
};

/** Nearest semitone (chromatic) or nearest string (instrument tunings, strings moved by `transpose` semitones). */
inline Target pickTarget (double midiPitch, int tuning, int transpose) noexcept
{
    Target t;
    const auto& info = getTuning (tuning);
    if (tuning == kChromatic || info.count == 0)
    {
        t.midiNote = (int) std::lround (midiPitch);
        t.cents = 100.0 * (midiPitch - t.midiNote);
        return t;
    }
    double best = 1.0e9;
    for (int i = 0; i < info.count; ++i)
    {
        const int m = info.notes[i] + transpose;
        const double d = midiPitch - m;
        if (std::abs (d) < best)
        {
            best = std::abs (d);
            t.midiNote = m;
            t.stringIndex = i;
            t.cents = 100.0 * d;
        }
    }
    return t;
}

/** "C", "C#", ... in English; "Do", "Do#", ... in Italian (keys note.C .. note.B), optionally with the octave (C4 = MIDI 60). */
inline juce::String noteName (int midi, bool withOctave)
{
    static const char* const keys[12] = { "note.C", "note.C", "note.D", "note.D", "note.E", "note.F",
                                          "note.F", "note.G", "note.G", "note.A", "note.A", "note.B" };
    static const bool sharp[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    const int pc = ((midi % 12) + 12) % 12;
    juce::String s = ofx::tr (keys[pc]);
    if (sharp[pc])
        s << "#";
    if (withOctave)
        s << (midi / 12 - 1 - (midi < 0 && midi % 12 != 0 ? 1 : 0));
    return s;
}
} // namespace ofx::tuner
