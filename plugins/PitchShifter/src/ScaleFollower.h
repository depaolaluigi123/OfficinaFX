// Officina Pitch Shifter - keeps the intervals on a musical scale: scale arithmetic and the tracker of the
// played note. GPLv3.
#pragma once

#include <ofx/dsp/PitchDetector.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::pitchshifter
{
inline constexpr int kNumScales = 12;

/** Pitch classes of a scale above its key, one bit each. Order of the `scaleType` choices. */
inline int scaleMask (int type) noexcept
{
    constexpr auto m = [] (auto... pc) { return ((1 << pc) | ...); };
    static constexpr int masks[kNumScales] = {
        m (0, 2, 4, 5, 7, 9, 11), // major
        m (0, 2, 3, 5, 7, 8, 10), // minor
        m (0, 2, 3, 5, 7, 8, 11), // harmonic minor
        m (0, 2, 3, 5, 7, 9, 11), // melodic minor (ascending form)
        m (0, 2, 3, 5, 7, 9, 10), // dorian
        m (0, 1, 3, 5, 7, 8, 10), // phrygian
        m (0, 2, 4, 6, 7, 9, 11), // lydian
        m (0, 2, 4, 5, 7, 9, 10), // mixolydian
        m (0, 1, 3, 5, 6, 8, 10), // locrian
        m (0, 2, 4, 7, 9),        // major pentatonic
        m (0, 3, 5, 7, 10),       // minor pentatonic
        m (0, 3, 5, 6, 7, 10),    // blues
    };
    return masks[std::clamp (type, 0, kNumScales - 1)];
}

inline bool inScale (int note, int key, int type) noexcept
{
    return (scaleMask (type) >> ((((note - key) % 12) + 12) % 12)) & 1;
}

/** Note of the scale nearest to `note`; on a tie the one nearer to `from` (the lower one if that is equal). */
inline int nearestScaleNote (int note, int key, int type, int from) noexcept
{
    for (int k = 0; k < 7; ++k)
    {
        const int lo = note - k, hi = note + k;
        const bool a = inScale (lo, key, type), b = inScale (hi, key, type);
        if (a && b)
            return std::abs (lo - from) <= std::abs (hi - from) ? lo : hi;
        if (a)
            return lo;
        if (b)
            return hi;
    }
    return note;
}

/** Interval (semitones) that sounds when `semitones` is wished above the played MIDI note. */
inline int scaleInterval (int played, int semitones, int key, int type) noexcept
{
    if (semitones % 12 == 0)
        return semitones;
    const int degree = nearestScaleNote (played, key, type, played);
    return nearestScaleNote (degree + semitones, key, type, degree) - degree;
}

/** The note being played, as a MIDI number: -1 when none has been clear for half a second. A change needs the
    pitch class to leave the present one by more than 0.65 semitones and to be seen by two analyses (octaves do not
    matter to an interval in a scale). Three detectors: one with a short window that hears notes from 100 Hz up in
    about 30 ms; one down to the low E of a bass, used while the first hears nothing; and a slow one for what is
    below that (down to the low B of a five string bass), which the other two cannot hold and which therefore has
    the last word there. */
class NoteTracker
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dsp::PitchDetector::Config c;
        c.periodsInWindow = 2.2;
        c.minHz = 100.0; // a 22 ms window
        c.hopSeconds = 0.004;
        quick.prepare (sampleRate, c);
        c.minHz = 40.0; // low E of a bass, in a 55 ms window
        c.hopSeconds = 0.008;
        deep.prepare (sampleRate, c);
        c.minHz = 27.5; // below the low B of a five string bass (30.9 Hz), in an 80 ms window
        c.hopSeconds = 0.01;
        c.internalRate = 5500.0; // nothing above 400 Hz is needed here, and the transform stays small
        c.maxHz = 400.0;
        lowest.prepare (sampleRate, c);
        recent.assign ((size_t) (0.08 * sampleRate), 0.0);
        lowHold = (int) (0.03 * sampleRate);
        hold = (int) (0.5 * sampleRate);
        quickHold = (int) (0.06 * sampleRate);
        reset();
    }
    void reset() noexcept
    {
        quick.reset();
        deep.reset();
        lowest.reset();
        std::fill (recent.begin(), recent.end(), 0.0);
        writeAt = 0;
        note = candidate = -1;
        age = 0;
        sinceQuick = quickHold;
        sinceLow = lowHold;
    }
    int push (double x) noexcept
    {
        recent[writeAt] = std::isfinite (x) ? x : 0.0;
        writeAt = writeAt + 1 == recent.size() ? 0 : writeAt + 1;
        if (sinceQuick < quickHold)
            ++sinceQuick;
        if (sinceLow < lowHold)
            ++sinceLow;
        if (lowest.push (x) && lowest.get().hz < kLow && clear (lowest.get(), 0.0, 0.08, 0.002))
        {
            sinceLow = 0;
            take (lowest.get().hz, true);
        }
        const bool deepReady = deep.push (x);
        if (quick.push (x) && sinceLow >= lowHold && clear (quick.get(), 110.0, 0.025))
        {
            sinceQuick = 0;
            take (quick.get().hz);
        }
        if (deepReady && sinceQuick >= quickHold && sinceLow >= lowHold)
        {
            if (clear (deep.get(), 0.0, 0.055))
                take (deep.get().hz);
            else
                candidate = -1;
        }
        if (note >= 0 && ++age > hold)
            note = -1;
        return note;
    }

private:
    bool clear (const dsp::PitchDetector::Result& r, double above, double window, double share = 0.0015) const noexcept
    {
        if (! r.voiced || r.hz <= above)
            return false;
        if (r.clarity >= kClarity && hasFundamental (r.hz, window, share))
            return true;
        // Low notes wobble, buzz or are damped and repeat less exactly: less clarity, but a plain fundamental.
        return r.hz < kBass && r.clarity >= kBassClarity && hasFundamental (r.hz, window, std::max (share, 0.006));
    }

    /** `exact`: the octave of this analysis is to be trusted, so it also corrects the one of the present note. */
    void take (double hz, bool exact = false) noexcept
    {
        const double p = 69.0 + 12.0 * std::log2 (hz / 440.0);
        const auto apart = [] (double a, double b) { const double d = a - b; return std::abs (d - 12.0 * std::round (d / 12.0)); };
        if (note >= 0 && apart (p, note) <= 0.65)
        {
            if (exact)
                note += 12 * (int) std::round ((p - note) / 12.0);
            candidate = -1;
            age = 0;
        }
        else
        {
            const int n = (int) std::lround (p);
            if (candidate >= 0 && apart (n, candidate) < 0.5)
            {
                note = n;
                candidate = -1;
                age = 0;
            }
            else
                candidate = n;
        }
    }

    /** Chords of near simple ratios repeat with the period of a low note that is not there: a note counts
        only if its own fundamental is (Hann windowed Goertzel over the last `window` seconds, with at least `share`
        of the power: 0.0015 is -28 dB, 0.002 is -27 dB). */
    bool hasFundamental (double hz, double window, double share) const noexcept
    {
        const size_t size = recent.size();
        const size_t n = std::min (size, (size_t) (window * fs));
        const double w = dsp::kTwoPi * hz / fs, coeff = 2.0 * std::cos (w), turn = dsp::kTwoPi / (double) n;
        const double c = std::cos (turn), s = std::sin (turn);
        double wc = 1.0, ws = 0.0, s1 = 0.0, s2 = 0.0, energy = 0.0, windowSum = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double hann = 0.5 - 0.5 * wc;
            const double v = recent[(writeAt + size - n + i) % size];
            const double s0 = hann * v + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
            energy += hann * v * v;
            windowSum += hann;
            const double next = wc * c - ws * s;
            ws = ws * c + wc * s;
            wc = next;
        }
        const double amplitude = 2.0 * std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / windowSum;
        return 0.5 * amplitude * amplitude >= share * energy / windowSum;
    }

    static constexpr double kClarity = 0.95; // below this: a chord, noise, or the start of a note
    static constexpr double kBass = 110.0, kBassClarity = 0.92; // Hz, and the clarity enough below it
    static constexpr double kLow = 40.5; // Hz: below this only the slow detector is right
    dsp::PitchDetector quick, deep, lowest;
    std::vector<double> recent;
    size_t writeAt = 0;
    double fs = 44100.0;
    int note = -1, candidate = -1, age = 0, hold = 22050, sinceQuick = 0, quickHold = 2646, sinceLow = 0, lowHold = 1323;
};

/** Linear glide of an interval, about 20 ms from one value to the next. */
struct Glide
{
    double value = 0.0, target = 0.0, step = 0.0;
    void snap (double v) noexcept { value = target = v; step = 0.0; }
    void set (double v, double samples) noexcept
    {
        if (v == target)
            return;
        target = v;
        step = (target - value) / samples;
    }
    void advance() noexcept
    {
        if (value == target)
            return;
        value += step;
        if ((step >= 0.0 && value >= target) || (step < 0.0 && value <= target))
            value = target;
    }
};
} // namespace ofx::pitchshifter
