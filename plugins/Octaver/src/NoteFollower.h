// OfficinaFX - follows the pitch of the note played on a guitar or a bass, for the effects that generate notes from
// it. Header only, no JUCE; used by the Octaver, the Feedback plugin and the Rig Chain. GPLv3.
#pragma once

#include <ofx/dsp/PitchDetector.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::follow
{
/** Three detectors: one with a short window that hears notes from 110 Hz up in about 25 ms; one down to the low E
    of a bass, used while the first hears nothing; and a slow one for what is below that (down to the low B of a
    five string bass), which the other two cannot hold and which therefore has the last word there. A new note has
    to be heard by two analyses (three for a jump of an octave with no new attack), so no passing wrong one is let
    out. No added latency: the audio is never delayed. prepare() allocates, nothing else does. */
class NoteFollower
{
public:
    /** `lowest`: the lowest pitch that is looked for (70 for a guitar, 27.5 for anything). */
    void prepare (double sampleRate, double lowestHz = 27.5)
    {
        fs = sampleRate;
        floorHz = lowestHz;
        dsp::PitchDetector::Config c;
        c.periodsInWindow = 2.2;
        c.minHz = 100.0; // a 22 ms window
        c.hopSeconds = 0.004;
        quick.prepare (sampleRate, c);
        c.minHz = std::max (40.0, lowestHz); // 40: the low E of a bass, in a 55 ms window
        c.hopSeconds = 0.006;
        deep.prepare (sampleRate, c);
        c.minHz = 27.5; // below the low B of a five string bass (30.9 Hz), in an 80 ms window
        c.hopSeconds = 0.01;
        c.internalRate = 5500.0; // nothing above 400 Hz is needed here, and the transform stays small
        c.maxHz = 400.0;
        low.prepare (sampleRate, c);
        recent.assign ((size_t) (0.08 * sampleRate), 0.0);
        lowHold = (int) (0.03 * sampleRate);
        quickHold = (int) (0.06 * sampleRate);
        attackHold = (int) (0.12 * sampleRate);
        hold = (int) (0.5 * sampleRate);
        slowUp = 1.0 - std::exp (-1.0 / (0.030 * sampleRate));
        fastDown = std::exp (-1.0 / (0.010 * sampleRate));
        reset();
    }

    void reset() noexcept
    {
        quick.reset();
        deep.reset();
        low.reset();
        std::fill (recent.begin(), recent.end(), 0.0);
        writeAt = 0;
        note = candidate = heardHz = 0.0;
        votes = 0;
        age = hold;
        fast = slow = 0.0;
        sinceAttack = attackHold;
        sinceQuick = quickHold;
        sinceLow = lowHold;
    }

    /** One input sample. True when the note was heard (again) or changed with it. */
    bool push (double x) noexcept
    {
        if (! std::isfinite (x))
            x = 0.0;
        recent[writeAt] = x;
        writeAt = writeAt + 1 == recent.size() ? 0 : writeAt + 1;
        if (sinceQuick < quickHold)
            ++sinceQuick;
        if (sinceLow < lowHold)
            ++sinceLow;
        if (sinceAttack < attackHold)
            ++sinceAttack;
        // an attack: the level jumps above what it has been
        fast = std::max (std::abs (x), fast * fastDown);
        struck = false;
        if (fast > 2.0 * slow && fast > 0.01)
        {
            struck = sinceAttack > quickHold;
            sinceAttack = 0;
        }
        slow += slowUp * (fast - slow);
        if (age < hold && ++age >= hold)
            note = heardHz = 0.0;

        bool news = false;
        if (low.push (x) && floorHz < kLow && low.get().hz < kLow && clear (low.get(), 0.0, 0.08, 0.002))
        {
            sinceLow = 0;
            news |= take (low.get().hz, true);
        }
        const bool deepReady = deep.push (x);
        if (quick.push (x) && sinceLow >= lowHold && clear (quick.get(), std::max (110.0, floorHz), 0.025))
        {
            sinceQuick = 0;
            // its short window tells a new note soon, but not its pitch finely: that is left to the longer one
            if (heardHz > 0.0 && std::abs (12.0 * std::log2 (quick.get().hz) - note) <= 0.65)
                votes = 0;
            else
                news |= take (quick.get().hz, false);
        }
        if (deepReady && sinceLow >= lowHold
            && (sinceQuick >= quickHold || (heardHz > 0.0 && std::abs (12.0 * std::log2 (deep.get().hz + 1.0e-9) - note) <= 0.65)))
        {
            // the long window is trusted from a lower clarity: real strings, at their onset, seldom reach the other one
            if (clear (deep.get(), floorHz * 0.97, 0.055) || (deep.get().voiced && deep.get().hz > floorHz * 0.97 && deep.get().clarity >= kVoiced && hasFundamental (deep.get().hz, 0.055, 0.0015)))
                news |= take (deep.get().hz, false);
            else
                votes = 0;
        }
        return news;
    }

    /** Pitch of the note in Hz, as last heard; 0 when none has been clear for half a second. */
    double hz() const noexcept { return heardHz; }
    /** Seconds since the note was last heard. */
    double silentFor() const noexcept { return age / fs; }
    /** True on the sample where a new attack is first seen: the note that was heard may no longer be the one. */
    bool attacked() const noexcept { return struck; }

private:
    bool clear (const dsp::PitchDetector::Result& r, double above, double window, double share = 0.0015) const noexcept
    {
        if (! r.voiced || r.hz <= above)
            return false;
        if (r.clarity >= (sinceAttack < attackHold ? kAttackClarity : kClarity) && hasFundamental (r.hz, window, share))
            return true;
        // Low notes wobble, buzz or are damped and repeat less exactly: less clarity, but a plain fundamental.
        return r.hz < kBass && r.clarity >= kBassClarity && hasFundamental (r.hz, window, std::max (share, 0.006));
    }

    /** `exact`: the octave of this analysis is to be trusted. */
    bool take (double hz, bool exact) noexcept
    {
        const double p = 12.0 * std::log2 (hz);
        const double step = std::abs (p - note);
        if (heardHz > 0.0 && step <= 0.65)
        {
            note = p; // a bend or a vibrato is followed
        }
        else
        {
            const bool octave = heardHz > 0.0 && ! exact && sinceAttack >= attackHold
                                && std::abs (step - 12.0 * std::round (step / 12.0)) < 0.65;
            votes = votes > 0 && std::abs (p - candidate) < 0.65 ? votes + 1 : 1;
            candidate = p;
            if (votes < (octave ? 6 : 2))
                return false;
            note = p;
        }
        votes = 0;
        age = 0;
        heardHz = hz;
        return true;
    }

    /** Chords of near simple ratios repeat with the period of a low note that is not there: a note counts only if
        its own fundamental is (Hann windowed Goertzel over the last `window` seconds, with at least `share` of the
        power: 0.0015 is -28 dB). */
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
    static constexpr double kAttackClarity = 0.88; // enough just after an attack, so that a note is heard at once
    static constexpr double kVoiced = 0.8;
    static constexpr double kBass = 110.0, kBassClarity = 0.9; // Hz, and the clarity enough below it
    static constexpr double kLow = 40.5; // Hz: below this only the slow detector is right
    dsp::PitchDetector quick, deep, low;
    std::vector<double> recent;
    size_t writeAt = 0;
    double fs = 44100.0, floorHz = 27.5, note = 0.0, candidate = 0.0, heardHz = 0.0;
    double fast = 0.0, slow = 0.0, fastDown = 0.0, slowUp = 0.0;
    bool struck = false;
    int votes = 0, age = 0, hold = 22050, sinceQuick = 0, quickHold = 2646, sinceLow = 0, lowHold = 1323, sinceAttack = 0, attackHold = 5292;
};
} // namespace ofx::follow
