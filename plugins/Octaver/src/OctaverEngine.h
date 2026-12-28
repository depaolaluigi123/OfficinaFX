// Officina Octaver - engine. Octaves below: Mono (flip-flop divider on the tracked note) or Poly (halved phases of a
// band bank). Octaves above: the band bank. No allocation after prepare(), no latency.
#pragma once

#include "NoteFollower.h"
#include "OctaveBank.h"
#include "OctaverIds.h"

#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>

#include <array>

namespace ofx::octaver
{
struct Params
{
    int engine = kMonoEngine;
    double gain[kVoices] { 0.5, 1.0, 1.0, 0.0, 0.0 }; ///< linear, already 0 when the voice is off
    double pan[kVoices] {};                           ///< -1..1
    double subTone = 5000.0, subDrive = 0.0, lowCut = 20.0, upTone = 12000.0, sensitivity = 0.5, mix = 1.0, outGain = 1.0;
    bool mono = false;
};

/** The divider of one note: a square wave at half and a quarter of the tracked period switches the sign of the
    filtered signal. The note follower tells which period that is and its period commands: a zero crossing near the
    time the next switch is due keeps the phase of the string; one far from it (a strong harmonic, the noise of a
    dying string) does not switch, and when none comes in time the sign turns over all the same, in a few
    milliseconds, moving a little at a time towards where the string is. From an attack until the follower has heard the note the crossings alone decide. When the note is
    no longer heard and dies away the voices below close. */
class Divider
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        for (auto* f : { &track[0], &track[1], &out1[0], &out1[1], &out2[0], &out2[1] })
            f->prepare (fs);
        follower.prepare (fs);
        for (auto& f : lock)
            f.prepare (fs);
        envDecay = std::exp (-1.0 / (0.050 * fs));
        peakDecay = std::exp (-1.0 / (kPeakFall * fs));
        softStep = 2.0 / (0.004 * fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto* f : { &track[0], &track[1], &out1[0], &out1[1], &out2[0], &out2[1] })
            f->reset();
        follower.reset();
        for (auto& f : lock)
            f.reset();
        env = envY = envF = minPeriod = 0.0;
        waiting = false;
        sinceNew = 0;
        sign1 = sign2 = gain1 = gain2 = gate = 1.0;
        slew = 2.0;
        peak = 0.0;
        closed = armed = false;
        missing = 0;
        sinceCrossing = 0;
        setTracking (400.0);
    }
    void setFloor (double f) noexcept { floor = f; }

    void process (double x, double& one, double& two) noexcept
    {
        if (follower.push (x))
        {
            const double hz = follower.hz();
            const bool other = std::abs (0.92 * fs / hz - minPeriod) > 0.05 * minPeriod;
            if (other)
                sinceNew = 0;
            if (other || waiting || closed)
                peak = envY; // the level of this note is measured from here
            waiting = closed = false;
            minPeriod = 0.92 * fs / hz;
            for (auto& f : lock)
                f.set (dsp::SvfFilter::Mode::BandPass, hz, 4.0);
            if (std::abs (hz - trackedHz) > 0.01 * trackedHz)
                setTracking (hz);
        }
        if (follower.attacked())
        {
            waiting = true; // until the follower has heard what was struck, the crossings alone decide again
            closed = false;
            peak = 0.0;
        }
        const double y = track[1].process (track[0].process (x));
        // the fundamental of the followed note alone (no phase shift at its pitch): where the switching is timed
        const double f = lock[1].process (lock[0].process (y));
        // only once that filter has rung up: until then the signal itself, which is there at once
        envY = std::max (std::abs (y), envY * envDecay);
        envF = std::max (std::abs (f), envF * envDecay);
        peak = std::max (peak * peakDecay, envY);
        sinceNew = std::min (sinceNew + 1, 1 << 20);
        const bool known = ! waiting && follower.hz() > 0.0;
        const bool locked = known && sinceNew > 8 * minPeriod && envF > 0.15 * envY;
        const double z = locked ? f : y;
        env = std::max (std::abs (z), env * envDecay);
        if (sinceCrossing < (1 << 20))
            ++sinceCrossing;
        // not heard any more and falling faster than a string rings: the note is over. What rings on without a clear
        // pitch (a chord) keeps its voices, or gets them back
        if (known && follower.silentFor() > kGoneAfter && envY < kGoneLevel * peak)
            closed = true;
        else if (closed && envY > kBackLevel * peak && env > floor)
            closed = false;
        bool crossed = false;
        if (z < -0.3 * env)
            armed = true;
        else if (armed && z >= 0.0 && env > floor)
        {
            armed = false;
            crossed = true;
        }
        if (! known || follower.silentFor() > kTrustFor) // no longer heard: the string itself decides again
        {
            if (crossed && ! closed)
            {
                flip (false);
                const double hz = fs / std::max (1, sinceCrossing);
                sinceCrossing = 0;
                if (hz > 40.0 && hz < 1500.0)
                    setTracking (trackedHz + 0.3 * (hz - trackedHz));
            }
        }
        else if (! closed)
        {
            const double period = fs / follower.hz();
            // near the time it is due, or the first after a long rest
            if (crossed && (std::abs (sinceCrossing - period) <= kWindow * period || sinceCrossing > 2.0 * period))
            {
                flip (false);
                sinceCrossing = missing = 0;
            }
            else if (crossed && locked && missing >= 2)
            {
                // several periods on the forced time: the string is elsewhere, move there a little at a time
                const double off = sinceCrossing < 0.5 * period ? sinceCrossing : sinceCrossing - period;
                sinceCrossing -= (int) std::clamp (off, -kNudge * period, kNudge * period);
            }
            else if (env > floor && sinceCrossing >= (1.0 + kLate) * period && sinceCrossing < 2.0 * period)
            {
                flip (true); // none where it was due: switch all the same, and count from where it was due
                sinceCrossing = (int) (kLate * period);
                ++missing;
            }
        }
        if (sinceCrossing == (int) (0.1 * fs))
        {
            minPeriod = 0.0;
            setTracking (400.0); // the note is over: listen wide again
        }
        output (y, one, two);
    }

private:
    // in periods: how far before the due time a crossing is taken, how long it is waited for, how fast the phase is
    // moved; and when a note is over (s, share of its recent peak, which falls with the time constant kPeakFall, s)
    static constexpr double kWindow = 0.1, kLate = 0.025, kGoneAfter = 0.03, kGoneLevel = 0.3, kNudge = 0.02;
    static constexpr double kPeakFall = 0.25, kBackLevel = 0.6, kTrustFor = 0.1;

    /** The next period. `soft`: not at a zero of the signal, so the sign turns over in 4 ms. */
    void flip (bool soft) noexcept
    {
        sign1 = -sign1;
        if (sign1 > 0.0)
            sign2 = -sign2;
        slew = soft ? softStep : 2.0;
    }
    void output (double y, double& one, double& two) noexcept
    {
        gain1 += std::clamp (sign1 - gain1, -slew, slew);
        gain2 += std::clamp (sign1 * sign2 - gain2, -slew, slew);
        gate += std::clamp ((closed ? 0.0 : 1.0) - gate, -0.5 * softStep, 0.5 * softStep);
        one = gate * 1.5 * out1[1].process (out1[0].process (y * gain1));
        two = gate * 2.0 * out2[1].process (out2[0].process (y * gain2));
    }
    void setTracking (double hz) noexcept
    {
        trackedHz = hz;
        using M = dsp::SvfFilter::Mode;
        for (auto& f : track)
            f.set (M::LowPass, std::clamp (hz * 1.3, 90.0, 900.0), 0.707);
        for (auto& f : out1)
            f.set (M::LowPass, std::clamp (hz * 0.8, 60.0, 800.0), 0.707);
        for (auto& f : out2)
            f.set (M::LowPass, std::clamp (hz * 0.45, 40.0, 400.0), 0.707);
    }
    double fs = 44100.0, env = 0.0, envDecay = 0.0, peakDecay = 0.0, sign1 = 1.0, sign2 = 1.0, trackedHz = 400.0, floor = 1.0e-4;
    int sinceCrossing = 0;
    bool armed = false;
    double minPeriod = 0.0, envY = 0.0, envF = 0.0;
    int sinceNew = 0;
    bool waiting = false, closed = false;
    int missing = 0;
    double gain1 = 1.0, gain2 = 1.0, gate = 1.0, peak = 0.0, slew = 2.0, softStep = 0.01;
    follow::NoteFollower follower;
    dsp::SvfFilter track[2], out1[2], out2[2], lock[2];
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        divider.prepare (fs);
        bank.prepare (fs);
        for (auto* f : { &subLp[0], &subLp[1], &upLp[0], &upLp[1], &dryHp[0], &dryHp[1] })
            f->prepare (fs);
        for (auto* p : allSmoothed())
            p->prepare (fs, 20.0);
        reset();
    }

    void reset() noexcept
    {
        divider.reset();
        bank.reset();
        bankIdle = true;
        for (auto* f : { &subLp[0], &subLp[1], &upLp[0], &upLp[1], &dryHp[0], &dryHp[1] })
            f->reset();
        lastSubTone = lastUpTone = lastLowCut = -1.0;
        snap = true;
    }

    void process (const Params& p, float* l, float* r, int n) noexcept
    {
        setTargets (p);
        divider.setFloor (1.0e-4 * std::pow (10.0, 2.0 - 4.0 * p.sensitivity));
        for (int i = 0; i < n; ++i)
        {
            double inL = std::isfinite (l[i]) ? std::clamp ((double) l[i], -32.0, 32.0) : 0.0;
            double inR = std::isfinite (r[i]) ? std::clamp ((double) r[i], -32.0, 32.0) : 0.0;
            if (p.mono)
                inL = inR = 0.5 * (inL + inR);
            const double x = 0.5 * (inL + inR);
            double g[kVoices], pl[kVoices], pr[kVoices];
            for (int v = 0; v < kVoices; ++v)
            {
                g[v] = gain[v].next();
                const double a = pan[v].next();
                pl[v] = std::min (1.0, 1.0 - a);
                pr[v] = std::min (1.0, 1.0 + a);
            }
            const double poly = engineMix.next();
            double one = 0.0, two = 0.0;
            if (poly < 1.0)
                divider.process (x, one, two);
            const bool down = poly > 0.0 && (g[kSub1] > 0.0 || g[kSub2] > 0.0);
            const bool need = down || g[kUp1] > 0.0 || g[kUp2] > 0.0;
            OctaveBank::Out b;
            if (need)
            {
                if (bankIdle)
                    bank.reset();
                bankIdle = false;
                b = bank.process ((float) x, down);
            }
            else
                bankIdle = true;

            const double s1 = g[kSub1] * (one + poly * (b.sub1 - one)), s2 = g[kSub2] * (two + poly * (b.sub2 - two));
            const double wl[2] = { pl[kSub2], pr[kSub2] }, wm[2] = { pl[kSub1], pr[kSub1] };
            const double drv = drive.next(), dg = 1.0 + 15.0 * drv, mk = std::pow (dg, -0.6);
            const double toneAmount = subToneOn.next(), upAmount = upToneOn.next(), cutAmount = lowCutOn.next();
            const double m = mix.next(), og = out.next();
            const double in[2] = { inL, inR };
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                double sub = s2 * wl[c] + s1 * wm[c];
                if (drv > 0.0)
                    sub += drv * (std::tanh (dg * sub) * mk - sub);
                const double sf = subLp[c].process (sub);
                sub += toneAmount * (sf - sub);
                double up = g[kUp1] * b.up1 * (c == 0 ? pl[kUp1] : pr[kUp1]) + g[kUp2] * b.up2 * (c == 0 ? pl[kUp2] : pr[kUp2]);
                const double uf = upLp[c].process (up);
                up += upAmount * (uf - up);
                double dry = in[c];
                const double hp = dryHp[c].process (dry);
                dry += cutAmount * (hp - dry);
                dry *= g[kDry] * (c == 0 ? pl[kDry] : pr[kDry]);
                o[c] = (1.0 - m) * in[c] + m * (dry + sub + up);
            }
            if (p.mono)
                o[0] = o[1] = 0.5 * (o[0] + o[1]);
            o[0] *= og;
            o[1] *= og;
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1]))
            {
                reset();
                o[0] = o[1] = 0.0;
            }
            l[i] = (float) std::clamp (o[0], -32.0, 32.0);
            r[i] = (float) std::clamp (o[1], -32.0, 32.0);
        }
    }

private:
    std::array<dsp::SmoothedParam*, 2 * kVoices + 7> allSmoothed() noexcept
    {
        return { &gain[0], &gain[1], &gain[2], &gain[3], &gain[4], &pan[0], &pan[1], &pan[2], &pan[3], &pan[4],
                 &engineMix, &drive, &subToneOn, &upToneOn, &lowCutOn, &mix, &out };
    }
    void set (dsp::SmoothedParam& s, double v) noexcept
    {
        if (snap)
            s.setCurrent (v);
        else
            s.setTarget (v);
    }
    void setTargets (const Params& p) noexcept
    {
        for (int v = 0; v < kVoices; ++v)
        {
            set (gain[v], p.gain[v]);
            set (pan[v], p.pan[v]);
        }
        set (engineMix, p.engine == kPolyEngine ? 1.0 : 0.0);
        set (drive, p.subDrive);
        // at the end of their range the three filters are out of the path
        set (subToneOn, p.subTone < 4990.0 ? 1.0 : 0.0);
        set (upToneOn, p.upTone < 11980.0 ? 1.0 : 0.0);
        set (lowCutOn, p.lowCut > 20.1 ? 1.0 : 0.0);
        set (mix, p.mix);
        set (out, p.outGain);
        using M = dsp::SvfFilter::Mode;
        if (p.subTone != lastSubTone)
        {
            lastSubTone = p.subTone;
            for (auto& f : subLp)
                f.set (M::LowPass, p.subTone, 0.707);
        }
        if (p.upTone != lastUpTone)
        {
            lastUpTone = p.upTone;
            for (auto& f : upLp)
                f.set (M::LowPass, p.upTone, 0.707);
        }
        if (p.lowCut != lastLowCut)
        {
            lastLowCut = p.lowCut;
            for (auto& f : dryHp)
                f.set (M::HighPass, p.lowCut, 0.707);
        }
        snap = false;
    }

    double fs = 44100.0, lastSubTone = -1.0, lastUpTone = -1.0, lastLowCut = -1.0;
    bool snap = true, bankIdle = true;
    Divider divider;
    OctaveBank bank;
    dsp::SvfFilter subLp[2], upLp[2], dryHp[2];
    dsp::SmoothedParam gain[kVoices], pan[kVoices], engineMix, drive, subToneOn, upToneOn, lowCutOn, mix, out;
};
} // namespace ofx::octaver
