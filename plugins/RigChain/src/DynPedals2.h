// OfficinaFX Rig Chain - limiter, multiband compressor, swell, volume, transient shaper, noise reducer. GPLv3.
#pragma once

#include "Pedal.h"

#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/SvfFilter.h>

namespace ofx::rigchain
{
/** Peak follower with separate attack and release times (0 = immediate). */
struct Follower
{
    double up = 1.0, down = 1.0, v = 0.0;
    void set (double fs, double attackSeconds, double releaseSeconds) noexcept
    {
        up = attackSeconds > 0.0 ? 1.0 - std::exp (-1.0 / (attackSeconds * fs)) : 1.0;
        down = releaseSeconds > 0.0 ? 1.0 - std::exp (-1.0 / (releaseSeconds * fs)) : 1.0;
    }
    void reset() noexcept { v = 0.0; }
    double next (double x) noexcept
    {
        v += (x > v ? up : down) * (x - v);
        if (v < 1.0e-12)
            v = 0.0;
        return v;
    }
};

inline double linkedPeak (float l, float r) noexcept { return std::max (std::abs ((double) l), std::abs ((double) r)); }
inline double levelDb (double v) noexcept { return 20.0 * std::log10 (v + 1.0e-9); }

/** Zero latency: a fast gain reduction, then a ceiling at the threshold that is soft over its last dB. */
class LimiterPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        threshold.prepare (fs);
        output.prepare (fs);
        reset();
    }
    void reset() override
    {
        threshold.reset();
        output.reset();
        gain = 1.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Limiter);
        threshold.set (dbGain (knobValue (info.knobs[0], k[0])));
        release = 1.0 - std::exp (-1.0 / (knobValue (info.knobs[1], k[1]) * 0.001 * fs));
        output.set (dbGain (knobValue (info.knobs[2], k[2])));
        attack = 1.0 - std::exp (-1.0 / (0.0005 * fs));
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double t = threshold.next(), in = linkedPeak (l[i], r[i]);
            const double target = in > t ? t / in : 1.0;
            gain += (target < gain ? attack : release) * (target - gain);
            const double o = output.next();
            l[i] = (float) (ceiling (l[i] * gain, t) * o);
            r[i] = (float) (ceiling (r[i] * gain, t) * o);
        }
    }

private:
    static double ceiling (double x, double t) noexcept
    {
        const double knee = 0.891 * t, a = std::abs (x);
        return a <= knee ? x : std::copysign (knee + (t - knee) * std::tanh ((a - knee) / (t - knee)), x);
    }
    double fs = 44100.0, gain = 1.0, attack = 0.0, release = 0.0;
    Knob threshold, output;
};

/** Three bands split at 150 Hz and 1.6 kHz, 4:1 each. The make-up is half the reduction that a
    signal at -12 dBFS would get. */
class MultiCompPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& x : split)
        {
            x.prepare (fs, 3);
            x.setFrequency (0, 150.0);
            x.setFrequency (1, 1600.0);
        }
        for (auto& a : amount)
            a.prepare (fs);
        output.prepare (fs);
        for (auto& e : env)
            e.set (fs, 0.005, 0.150);
        reset();
    }
    void reset() override
    {
        for (auto& x : split)
            x.reset();
        for (auto& a : amount)
            a.reset();
        output.reset();
        for (auto& e : env)
            e.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        for (int b = 0; b < 3; ++b)
            amount[b].set (k[b]);
        output.set (dbGain (knobValue (pedalInfo (MultiComp).knobs[3], k[3])));
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            double left[dsp::Crossover::kMaxBands], right[dsp::Crossover::kMaxBands];
            split[0].process (l[i], left);
            split[1].process (r[i], right);
            double a = 0.0, b = 0.0;
            for (int band = 0; band < 3; ++band)
            {
                const double m = amount[band].next();
                const double level = levelDb (env[band].next (std::max (std::abs (left[band]), std::abs (right[band]))));
                const double t = -40.0 * m, slope = 0.75 * std::min (1.0, 10.0 * m);
                const double g = dbGain (slope * (0.5 * std::max (0.0, -12.0 - t) - std::max (0.0, level - t)));
                a += left[band] * g;
                b += right[band] * g;
            }
            const double o = output.next();
            l[i] = (float) (a * o);
            r[i] = (float) (b * o);
        }
    }

private:
    double fs = 44100.0;
    dsp::Crossover split[2];
    Follower env[3];
    Knob amount[3], output;
};

/** Each new note restarts a volume ramp. */
class SwellPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        fast.set (fs, 0.001, 0.020);
        slow.set (fs, 0.060, 0.060);
        depth.prepare (fs);
        smooth = 1.0 - std::exp (-1.0 / (0.004 * fs));
        reset();
    }
    void reset() override
    {
        fast.reset();
        slow.reset();
        depth.reset();
        ramp = gain = 0.0;
        guard = 0;
        primed = true;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Swell);
        rise = 1.0 / (knobValue (info.knobs[0], k[0]) * 0.001 * fs);
        floorLevel = dbGain (-30.0 - 40.0 * k[1]);
        ratio = 1.4 + 3.0 * (1.0 - k[1]);
        depth.set (k[2]);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double in = linkedPeak (l[i], r[i]);
            const double f = fast.next (in), s = slow.next (in);
            if (guard > 0)
                --guard;
            if (f < floorLevel)
            {
                primed = true;
                ramp = std::max (0.0, ramp - 1.0 / (0.05 * fs));
            }
            else
            {
                if (guard == 0 && (primed || f > ratio * s))
                {
                    ramp = 0.0;
                    guard = (int) (0.12 * fs);
                    primed = false;
                }
                ramp = std::min (1.0, ramp + rise);
            }
            const double d = depth.next();
            gain += smooth * ((1.0 - d) + d * ramp - gain);
            l[i] = (float) (l[i] * gain);
            r[i] = (float) (r[i] * gain);
        }
    }

private:
    double fs = 44100.0, ramp = 0.0, gain = 0.0, rise = 0.0, floorLevel = 0.0, ratio = 2.0, smooth = 0.0;
    int guard = 0;
    bool primed = true;
    Follower fast, slow;
    Knob depth;
};

/** A volume pedal; at 100 % it is a wire. */
class VolumePedal : public Pedal
{
public:
    void prepare (double fs, int) override { gain.prepare (fs); }
    void reset() override { gain.reset(); }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Volume);
        const double min = knobValue (info.knobs[1], k[1]);
        const double low = min <= -79.9 ? 0.0 : dbGain (min), v = k[0];
        const double taper = stepIndex (info.knobs[2], k[2]) == 0 ? (std::pow (10.0, 2.0 * v) - 1.0) / 99.0 : v;
        gain.set (v >= 1.0 ? 1.0 : low + (1.0 - low) * taper);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = (float) gain.next();
            l[i] *= g;
            r[i] *= g;
        }
    }

private:
    Knob gain;
};

/** Level independent: compares followers of different speeds to find attacks and tails. */
class TransientPedal : public Pedal
{
public:
    void prepare (double fs, int) override
    {
        quick.set (fs, 0.0005, 0.100);
        lazy.set (fs, 0.025, 0.100);
        shortTail.set (fs, 0.001, 0.040);
        longTail.set (fs, 0.001, 0.600);
        for (auto* k : { &attack, &sustain, &output })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto* f : { &quick, &lazy, &shortTail, &longTail })
            f->reset();
        for (auto* k : { &attack, &sustain, &output })
            k->reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Transient);
        attack.set (knobValue (info.knobs[0], k[0]));
        sustain.set (knobValue (info.knobs[1], k[1]));
        output.set (knobValue (info.knobs[2], k[2]));
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double in = linkedPeak (l[i], r[i]);
            const double a = levelDb (quick.next (in)) - levelDb (lazy.next (in));
            const double s = levelDb (longTail.next (in)) - levelDb (shortTail.next (in));
            double db = attack.next() * juce::jlimit (0.0, 1.0, a / 10.0);
            db += sustain.next() * juce::jlimit (0.0, 1.0, s / 10.0);
            const float g = (float) dbGain (db + output.next());
            l[i] *= g;
            r[i] *= g;
        }
    }

private:
    Follower quick, lazy, shortTail, longTail;
    Knob attack, sustain, output;
};

/** Below the threshold: downward expansion and a low-pass that closes from 12 to 1.5 kHz. */
class NoiseReducerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& f : lp)
            f.prepare (fs);
        env.set (fs, 0.002, 0.100);
        amount.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& f : lp)
            f.reset();
        env.reset();
        amount.reset();
        counter = 0;
        gain = 1.0;
        blend = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        threshold = knobValue (pedalInfo (NoiseReducer).knobs[0], k[0]);
        amount.set (k[1]);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double e = env.next (linkedPeak (l[i], r[i])), a = amount.next();
            if (counter == 0)
            {
                const double under = std::max (0.0, threshold - levelDb (e));
                gain = dbGain (-std::min (40.0, 2.0 * a * under));
                blend = std::min (1.0, under / 3.0) * std::min (1.0, 4.0 * a);
                const double hz = 12000.0 * std::pow (0.125, std::min (1.0, under / 12.0));
                for (auto& f : lp)
                    f.set (dsp::SvfFilter::Mode::LowPass, hz, 0.707);
            }
            counter = (counter + 1) & 15;
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                const double x = *io[c], y = lp[c].process (x);
                *io[c] = (float) ((x + blend * (y - x)) * gain);
            }
        }
    }

private:
    double fs = 44100.0, threshold = -55.0, gain = 1.0, blend = 0.0;
    int counter = 0;
    dsp::SvfFilter lp[2];
    Follower env;
    Knob amount;
};
} // namespace ofx::rigchain
