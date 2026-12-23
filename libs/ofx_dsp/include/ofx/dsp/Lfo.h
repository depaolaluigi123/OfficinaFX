// OfficinaFX - LFO with several shapes, phase offset and tempo sync. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

#include <cstdint>

namespace ofx::dsp
{
enum class LfoShape
{
    Sine = 0,
    Triangle,
    SawUp,
    SawDown,
    Square,
    SampleHold,
    SmoothRandom
};

/** Note values for tempo-synced rates (a bar is 4 beats). */
enum class NoteDivision
{
    N1_64 = 0, N1_32, N1_16, N1_8, N1_4, N1_2, N1_1, Bars2, Bars4, Bars8
};

enum class NoteModifier { Straight = 0, Dotted, Triplet };

inline constexpr int kNumNoteDivisions = 10;

/** Length of one note value in quarter-note beats (1/4 = 1 beat, dotted x1.5, triplet x2/3). */
inline double noteBeats (NoteDivision d, NoteModifier m = NoteModifier::Straight) noexcept
{
    static constexpr double beats[kNumNoteDivisions] = { 0.0625, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
    const double b = beats[static_cast<int> (d)];
    return m == NoteModifier::Dotted ? b * 1.5 : m == NoteModifier::Triplet ? b * (2.0 / 3.0) : b;
}

/** Rate in Hz of one cycle per `beats` at the given tempo. */
inline double beatsToHz (double bpm, double beats) noexcept
{
    return bpm / (60.0 * std::max (1.0e-6, beats));
}

/** Bipolar (-1..+1) LFO. next() returns the value for the current phase, then advances.
    Sine/triangle start at 0 and rise; saw up starts at -1; square starts high; the two random shapes
    pick a new value at the start of every cycle (deterministic generator, reseed with setSeed). */
class Lfo
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        setFrequency (frequency);
        reset();
    }

    void setShape (LfoShape s) noexcept { shape = s; }
    void setFrequency (double hz) noexcept
    {
        frequency = hz;
        increment = std::clamp (hz, 0.0, 0.5 * fs) / fs;
    }

    /** Tempo synced rate: one cycle every `beatsPerCycle` quarter notes. */
    void setTempoSync (double bpm, double beatsPerCycle) noexcept { setFrequency (beatsToHz (bpm, beatsPerCycle)); }

    /** Phase offset in cycles (0..1). */
    void setPhaseOffset (double cycles) noexcept { offset = cycles - std::floor (cycles); }

    /** Locks the phase to the host position (PPQ in quarter notes), so the LFO follows the timeline. */
    void lockToPpq (double ppq, double beatsPerCycle) noexcept
    {
        const double c = ppq / std::max (1.0e-6, beatsPerCycle);
        phase = c - std::floor (c);
    }

    void setSeed (uint32_t s) noexcept { rng = s != 0 ? s : 1u; }

    void reset (double startPhase = 0.0) noexcept
    {
        phase = startPhase;
        lastP = -1.0;
        current = target = 0.0;
        drawRandom();
        previous = 0.0;
    }

    double getPhase() const noexcept { return phase; }

    double next() noexcept
    {
        double p = phase + offset;
        p -= std::floor (p);
        double v = 0.0;
        switch (shape)
        {
            case LfoShape::Sine: v = std::sin (kTwoPi * p); break;
            case LfoShape::Triangle: v = p < 0.25 ? 4.0 * p : p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0; break;
            case LfoShape::SawUp: v = 2.0 * p - 1.0; break;
            case LfoShape::SawDown: v = 1.0 - 2.0 * p; break;
            case LfoShape::Square: v = p < 0.5 ? 1.0 : -1.0; break;
            case LfoShape::SampleHold:
            case LfoShape::SmoothRandom:
            {
                if (p < lastP) // new cycle
                {
                    previous = target;
                    drawRandom();
                }
                lastP = p;
                if (shape == LfoShape::SampleHold)
                    v = target;
                else
                {
                    const double t = 0.5 - 0.5 * std::cos (kPi * p);
                    v = previous + (target - previous) * t;
                }
                break;
            }
        }
        phase += increment;
        phase -= std::floor (phase);
        return v;
    }

private:
    void drawRandom() noexcept
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        target = (double) rng / 2147483648.0 - 1.0;
        current = target;
    }

    double fs = 44100.0, frequency = 1.0, increment = 0.0, phase = 0.0, offset = 0.0, lastP = -1.0;
    double current = 0.0, target = 0.0, previous = 0.0;
    uint32_t rng = 0x1234567u;
    LfoShape shape = LfoShape::Sine;
};
} // namespace ofx::dsp
