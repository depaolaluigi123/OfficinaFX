// DSP pieces of the resonator: loop design (exact pitch and decay) and the tuned feedback line.
#pragma once

#include "StringResonatorIds.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::stringresonator
{
inline constexpr double kMaxLoopGain = 0.99998; ///< g * max|LP| never exceeds this (see SPEC: decay limit)
inline constexpr double kMinNote = 12.0, kMaxNote = 108.0;
inline constexpr double kMinHz = 15.0;

/** Semitone offsets of the six voices from the root for every chord (Custom uses its own notes). */
inline const int* chordOffsets (int chord) noexcept
{
    static const int table[kNumChords][kVoices] = {
        { 0, 0, 0, 0, 0, 0 },         // Custom (unused)
        { 0, 0, 0, 0, 0, 0 },         // Unison
        { 0, 12, 24, -12, 36, -24 },  // Octaves
        { 0, 7, 12, 19, 24, 31 },     // Fifths
        { 0, 4, 7, 12, 16, 19 },      // Major
        { 0, 3, 7, 12, 15, 19 },      // Minor
        { 0, 5, 7, 12, 17, 19 },      // Sus4
        { 0, 4, 7, 11, 12, 16 },      // Major 7
        { 0, 3, 7, 10, 12, 15 },      // Minor 7
        { 0, 4, 7, 10, 12, 16 }       // Dominant 7
    };
    return table[std::clamp (chord, 0, (int) kNumChords - 1)];
}

inline double noteToHz (double note) noexcept { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

/** Magnitude and phase delay (samples) at w (rad/sample) of the loop filter y = (1 - p) x + p y1. */
inline double onePoleMagnitude (double p, double w) noexcept
{
    return (1.0 - p) / std::sqrt (std::max (1.0e-30, 1.0 - 2.0 * p * std::cos (w) + p * p));
}
inline double onePolePhaseDelay (double p, double w) noexcept
{
    return std::atan2 (p * std::sin (w), 1.0 - p * std::cos (w)) / w;
}

/** Everything the feedback line needs. The total loop delay at f0 (integer part, all-pass phase delay and loop
    filter phase delay) equals fs / f0 (Positive) or fs / (2 f0) with an inverted sign (Negative). */
struct LoopDesign
{
    int n = 1;           ///< integer part of the delay (>= 1: the loop reads before it writes)
    double a = 0.0;      ///< first-order all-pass coefficient
    double p = 0.0;      ///< loop low-pass pole (unity gain at DC)
    double g = 0.0;      ///< signed loop gain
    double gEff = 0.0;   ///< |g| * |LP (f0)|: what the fundamental keeps per round trip
    double loopSeconds = 0.0;
};

/** Pole of the loop low-pass for a cutoff (Hz). */
inline double poleForCutoff (double fs, double fc) noexcept { return std::exp (-ofx::dsp::kTwoPi * fc / fs); }

/** `pBright` is the pole chosen by the brightness. When the decay needs more fundamental gain than that pole leaves
    (g would exceed kMaxLoopGain), the pole is reduced: the decay time is honoured first, the brightness second. */
inline LoopDesign designLoop (double fs, double f0, bool negative, double decaySeconds, double pBright) noexcept
{
    LoopDesign d;
    f0 = std::clamp (f0, kMinHz, 0.2 * fs);
    const double w = ofx::dsp::kTwoPi * f0 / fs;
    const double loop = (negative ? 0.5 : 1.0) * fs / f0;
    d.loopSeconds = loop / fs;
    const double target = std::pow (10.0, -3.0 * d.loopSeconds / std::max (1.0e-3, decaySeconds));
    const double need = target / kMaxLoopGain;

    double p = pBright;
    if (need >= 1.0)
        p = 0.0;
    else
    {
        const double m = need * need, eps = 1.0 - m;
        const double A = 1.0 - m * std::cos (w); // >= eps
        const double pMax = (A - std::sqrt (std::max (0.0, (A - eps) * (A + eps)))) / eps;
        p = std::min (p, pMax);
    }
    d.p = std::clamp (p, 0.0, 0.999);

    const double mag = onePoleMagnitude (d.p, w);
    d.gEff = std::min (target, kMaxLoopGain * mag);
    const double g = d.gEff / mag;
    d.g = negative ? -g : g;

    const double tauLp = onePolePhaseDelay (d.p, w);
    d.n = std::max (1, (int) std::floor (loop - tauLp - 0.5));
    const double tau = std::clamp (loop - tauLp - (double) d.n, 0.2, 2.0); // wanted phase delay of the all-pass
    const double f = std::tan (0.5 * w * tau) / std::tan (0.5 * w);       // exact at f0, not only at DC
    d.a = (1.0 - f) / (1.0 + f);
    return d;
}

/** Transparent below +-2.0 (+6 dBFS), smooth and bounded by +-4.0 above. */
inline double loopSoftClip (double x) noexcept
{
    constexpr double knee = 2.0, room = 2.0;
    const double ax = std::abs (x);
    if (ax <= knee)
        return x;
    return std::copysign (knee + room * std::tanh ((ax - knee) / room), x);
}

/** Delay line + first-order all-pass + one-pole low-pass in a feedback loop. */
class TunedLine
{
public:
    void prepare (int maxDelay)
    {
        int size = 16;
        while (size < maxDelay + 16)
            size <<= 1;
        buf.assign ((size_t) size, 0.0);
        mask = size - 1;
        reset();
    }

    void reset() noexcept
    {
        std::fill (buf.begin(), buf.end(), 0.0);
        w = 0;
        apY = lpY = 0.0;
    }

    /** Returns the new loop signal s[m] = in + g LP (AP (s[m - n])). */
    double process (double in, const LoopDesign& d) noexcept
    {
        const double xa = buf[(size_t) ((w - d.n) & mask)];
        const double xb = buf[(size_t) ((w - d.n - 1) & mask)];
        const double y = d.a * (xa - apY) + xb;
        apY = y;
        lpY = y + d.p * (lpY - y);
        const double s = loopSoftClip (in + d.g * lpY);
        buf[(size_t) w] = s;
        w = (w + 1) & mask;
        return s;
    }

private:
    std::vector<double> buf;
    int mask = 15, w = 0;
    double apY = 0.0, lpY = 0.0;
};

/** Note names: "C-1" .. "G9" (MIDI 0..127), as in the other plugins of the suite. */
inline const char* noteLetter (int note) noexcept
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((note % 12) + 12) % 12];
}
} // namespace ofx::stringresonator
