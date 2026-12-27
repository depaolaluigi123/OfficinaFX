// Officina Slicer - engine: a step clock opens and closes a gate; two more lanes move the balance and a low-pass.
// No allocation, no latency.
#pragma once

#include "SlicerIds.h"

#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>

#include <algorithm>
#include <cmath>

namespace ofx::slicer
{
struct StepData
{
    float level = 1.0f, chance = 1.0f, pan = 0.0f, filter = 1.0f; ///< 0..1, pan -1..1
    bool tie = false, accent = false;
};

struct Params
{
    StepData step[kSteps];
    int length = 16, retrigger = kByHost;
    double stepBeats = 0.25, freeHz = 0.0; ///< freeHz > 0: steps per second instead of the tempo
    double swing = 0.0, gate = 0.62, attackSeconds = 0.008, releaseSeconds = 0.008, depth = 1.0, resonance = 0.2,
           accentDb = 3.0, mix = 1.0, outGain = 1.0;
    bool panOn = false, filterOn = false, mono = false;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& f : lp)
            f.prepare (fs);
        for (auto* s : { &depth, &mix, &out, &panAmount, &filterAmount })
            s->prepare (fs, 20.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : lp)
            f.reset();
        position = 0.0;
        lastPpq = -1.0e18;
        gain = 1.0;
        pan = 0.0;
        cutoff = 1.0;
        fast = slow = 0.0;
        guard = counter = 0;
        step = -1;
        snap = true;
    }

    int currentStep() const noexcept { return step; }

    void process (const Params& p, const dsp::HostTempo& tempo, float* l, float* r, int n) noexcept
    {
        set (depth, p.depth);
        set (mix, p.mix);
        set (out, p.outGain);
        set (panAmount, p.panOn ? 1.0 : 0.0);
        set (filterAmount, p.filterOn ? 1.0 : 0.0);
        snap = false;

        const double beats = std::max (1.0e-3, p.stepBeats);
        const double increment = p.freeHz > 0.0 ? p.freeHz / fs : std::clamp (tempo.bpm, 20.0, 999.0) / 60.0 / fs / beats;
        // lock to the host once per host block; `position` counts in steps
        if (p.retrigger == kByHost && p.freeHz <= 0.0 && tempo.playing && tempo.hasPpq && tempo.ppq != lastPpq)
        {
            position = tempo.ppq / beats;
            lastPpq = tempo.ppq;
        }
        const double up = 1.0 - std::exp (-1.0 / (std::max (1.0e-4, p.attackSeconds) * fs));
        const double down = 1.0 - std::exp (-1.0 / (std::max (1.0e-4, p.releaseSeconds) * fs));
        const double accentGain = std::pow (10.0, p.accentDb / 20.0);
        const int length = std::clamp (p.length, 1, kSteps);
        const double q = 0.707 + 6.0 * p.resonance;

        for (int i = 0; i < n; ++i)
        {
            double x[2] = { clean (l[i]), clean (r[i]) };
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            if (p.retrigger == kByInput)
            {
                const double in = std::max (std::abs (x[0]), std::abs (x[1]));
                fast += (in > fast ? 1.0 - std::exp (-1.0 / (0.001 * fs)) : 1.0 - std::exp (-1.0 / (0.020 * fs))) * (in - fast);
                slow += (1.0 - std::exp (-1.0 / (0.060 * fs))) * (in - slow);
                if (guard > 0)
                    --guard;
                else if (fast > 0.01 && fast > 2.5 * slow)
                {
                    position = 0.0;
                    guard = (int) (0.12 * fs);
                }
            }

            // swing: the odd steps of each pair start later
            const double at = position + 1.0e-9;
            const double pair = std::floor (at * 0.5);
            const double inPair = at - 2.0 * pair, split = 1.0 + 0.5 * p.swing;
            const bool second = inPair >= split;
            const long long whole = 2 * (long long) pair + (second ? 1 : 0);
            const double fraction = second ? (inPair - split) / (2.0 - split) : inPair / split;
            step = (int) (((whole % length) + length) % length);
            const StepData& s = p.step[step];
            const bool plays = s.chance >= 1.0f || chanceOf (whole) < (double) s.chance;
            const bool open = plays && (s.tie || fraction < p.gate);
            const double target = open ? (double) s.level * (s.accent ? accentGain : 1.0) : 0.0;
            gain += (target > gain ? up : down) * (target - gain);
            pan += up * ((double) s.pan - pan);
            cutoff += up * ((double) s.filter - cutoff);
            position += increment;

            const double d = depth.next(), m = mix.next(), og = out.next(), pa = panAmount.next(), fa = filterAmount.next();
            const double g = 1.0 - d * (1.0 - gain);
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                double wet = x[c] * g * (1.0 + pa * (std::min (1.0, c == 0 ? 1.0 - pan : 1.0 + pan) - 1.0));
                if (fa > 0.0)
                {
                    if (counter == 0)
                        lp[c].set (dsp::SvfFilter::Mode::LowPass, 150.0 * std::pow (20000.0 / 150.0, std::clamp (cutoff, 0.0, 1.0)), q);
                    wet += fa * (lp[c].process (wet) - wet);
                }
                o[c] = (x[c] + m * (wet - x[c])) * og;
            }
            counter = (counter + 1) & 7;
            if (p.mono)
                o[0] = o[1] = 0.5 * (o[0] + o[1]);
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1]))
            {
                reset();
                o[0] = o[1] = 0.0;
            }
            l[i] = (float) std::clamp (o[0], -32.0, 32.0);
            r[i] = (float) std::clamp (o[1], -32.0, 32.0);
        }
    }

    /** 0..1, always the same for the same step of the timeline. */
    static double chanceOf (long long whole) noexcept
    {
        auto x = (std::uint64_t) whole * 0x9e3779b97f4a7c15ull + 0x632be59bd9b4e019ull;
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ull;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebull;
        x ^= x >> 31;
        return (double) (x >> 11) * (1.0 / 9007199254740992.0);
    }

private:
    static double clean (float v) noexcept { return std::isfinite (v) ? std::clamp ((double) v, -32.0, 32.0) : 0.0; }
    void set (dsp::SmoothedParam& s, double v) noexcept
    {
        if (snap)
            s.setCurrent (v);
        else
            s.setTarget (v);
    }

    double fs = 44100.0, position = 0.0, lastPpq = -1.0e18, gain = 1.0, pan = 0.0, cutoff = 1.0, fast = 0.0, slow = 0.0;
    int guard = 0, counter = 0, step = -1;
    bool snap = true;
    dsp::SvfFilter lp[2];
    dsp::SmoothedParam depth, mix, out, panAmount, filterAmount;
};
} // namespace ofx::slicer
