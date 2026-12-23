// OfficinaFX - safe reading of the host tempo / position (uses JUCE). GPLv3.
#pragma once

#include <ofx/dsp/Lfo.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>

namespace ofx::dsp
{
/** What a plugin needs to know about the host transport. Every field has a safe fallback. */
struct HostTempo
{
    double bpm = 120.0;   ///< fallback 120 when the host gives nothing usable
    double ppq = 0.0;     ///< quarter-note position at the start of the block (valid if hasPpq)
    bool hasPpq = false;
    bool playing = false;
    int numerator = 4, denominator = 4;

    double beatsPerBar() const noexcept { return 4.0 * numerator / std::max (1, denominator); }
};

/** Reads the tempo from the host. `playHead` may be null (e.g. offline tests). Call once per block. */
inline HostTempo readHostTempo (juce::AudioPlayHead* playHead) noexcept
{
    HostTempo t;
    if (playHead == nullptr)
        return t;

    if (const auto position = playHead->getPosition())
    {
        if (const auto bpm = position->getBpm())
            if (std::isfinite (*bpm) && *bpm >= 20.0 && *bpm <= 999.0)
                t.bpm = *bpm;
        if (const auto ppq = position->getPpqPosition())
            if (std::isfinite (*ppq))
            {
                t.ppq = *ppq;
                t.hasPpq = true;
            }
        t.playing = position->getIsPlaying();
        if (const auto sig = position->getTimeSignature())
            if (sig->numerator > 0 && sig->denominator > 0)
            {
                t.numerator = sig->numerator;
                t.denominator = sig->denominator;
            }
    }
    return t;
}

/** Samples in `beats` quarter notes at the tempo. */
inline double beatsToSamples (double bpm, double beats, double sampleRate) noexcept
{
    return beats * 60.0 / std::max (1.0, bpm) * sampleRate;
}

/** Length in beats of a tempo-synced note value. */
inline double syncedBeats (int divisionIndex, int modifierIndex) noexcept
{
    return noteBeats (static_cast<NoteDivision> (std::clamp (divisionIndex, 0, kNumNoteDivisions - 1)),
                      static_cast<NoteModifier> (std::clamp (modifierIndex, 0, 2)));
}
} // namespace ofx::dsp
