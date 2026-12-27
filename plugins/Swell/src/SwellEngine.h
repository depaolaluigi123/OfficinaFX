// Officina Swell - engine: a note detector (fast against slow follower) restarts a volume ramp. The optional
// look-ahead delays the sound so that the ramp starts before the attack arrives. No allocation after prepare().
#pragma once

#include "SwellIds.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>

#include <algorithm>
#include <cmath>

namespace ofx::swell
{
struct Params
{
    double attackSeconds = 0.404, sensitivity = 0.5, thresholdDb = -50.0, holdSeconds = 0.0, releaseSeconds = 0.05,
           depth = 1.0, filter = 0.0, resonance = 0.2, mix = 1.0, outGain = 1.0;
    int curve = kLinear, retrigger = kEveryNote, lookAhead = 0; ///< look-ahead in samples
    bool mono = false;
};

inline double shape (int curve, double x) noexcept
{
    if (curve == kExponential)
        return (std::exp (4.0 * x) - 1.0) / (std::exp (4.0) - 1.0);
    if (curve == kSShape)
        return x * x * (3.0 - 2.0 * x);
    return x;
}

class Engine
{
public:
    static constexpr double kMaxLookAheadSeconds = 0.010;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fastUp = coefficient (0.001);
        fastDown = coefficient (0.020);
        slowBoth = coefficient (0.060);
        smooth = coefficient (0.004);
        for (auto& d : line)
            d.prepare ((int) std::ceil (kMaxLookAheadSeconds * fs) + 8);
        for (auto& f : lp)
            f.prepare (fs);
        for (auto* s : { &depth, &filterOn, &mix, &out })
            s->prepare (fs, 20.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : line)
            d.reset();
        for (auto& f : lp)
            f.reset();
        fast = slow = ramp = gain = 0.0;
        guard = quiet = counter = wait = 0;
        primed = true;
        snap = true;
    }

    double currentGain() const noexcept { return gain; }
    double currentLevel() const noexcept { return fast; }

    /** `side` may be null: then the sound itself triggers. */
    void process (const Params& p, float* l, float* r, const float* sideL, const float* sideR, int n) noexcept
    {
        set (depth, p.depth);
        set (filterOn, p.filter);
        set (mix, p.mix);
        set (out, p.outGain);
        snap = false;
        const double rise = 1.0 / std::max (1.0, p.attackSeconds * fs);
        const double fall = 1.0 / std::max (1.0, p.releaseSeconds * fs);
        const double floorLevel = std::pow (10.0, p.thresholdDb / 20.0);
        const double ratio = 1.4 + 3.0 * (1.0 - p.sensitivity);
        const int holdSamples = (int) (p.holdSeconds * fs);
        const double q = 0.707 + 7.0 * p.resonance;
        for (int i = 0; i < n; ++i)
        {
            double x[2] = { clean (l[i]), clean (r[i]) };
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            const double in = sideL != nullptr ? std::max (std::abs (clean (sideL[i])), std::abs (clean (sideR[i])))
                                               : std::max (std::abs (x[0]), std::abs (x[1]));
            fast += (in > fast ? fastUp : fastDown) * (in - fast);
            slow += slowBoth * (in - slow);
            if (fast < 1.0e-12)
                fast = 0.0;
            if (slow < 1.0e-12)
                slow = 0.0;
            if (guard > 0)
                --guard;
            if (fast < floorLevel)
            {
                if (quiet >= holdSamples)
                {
                    primed = true;
                    ramp = std::max (0.0, ramp - fall);
                }
                else
                {
                    ++quiet;
                    ramp = std::min (1.0, ramp + rise);
                }
            }
            else
            {
                quiet = 0;
                if (guard == 0 && (primed || (p.retrigger == kEveryNote && fast > ratio * slow)))
                {
                    ramp = 0.0;
                    guard = (int) (0.12 * fs);
                    primed = false;
                    wait = p.lookAhead; // the ramp starts when the delayed attack arrives
                }
                if (wait > 0)
                    --wait;
                else
                    ramp = std::min (1.0, ramp + rise);
            }
            const double d = depth.next(), shaped = shape (p.curve, ramp);
            gain += smooth * ((1.0 - d) + d * shaped - gain);

            const double amount = filterOn.next(), m = mix.next(), og = out.next();
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                line[c].write (x[c]);
                const double delayed = p.lookAhead > 0 ? line[c].read ((double) p.lookAhead) : x[c];
                line[c].advance();
                double wet = delayed * gain;
                if (amount > 0.0)
                {
                    if (counter == 0)
                        lp[c].set (dsp::SvfFilter::Mode::LowPass,
                                   20000.0 * std::pow (150.0 / 20000.0, amount * (1.0 - std::clamp (gain, 0.0, 1.0))), q);
                    wet = lp[c].process (wet);
                }
                o[c] = (delayed + m * (wet - delayed)) * og;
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

private:
    static double clean (float v) noexcept { return std::isfinite (v) ? std::clamp ((double) v, -32.0, 32.0) : 0.0; }
    double coefficient (double seconds) const noexcept { return 1.0 - std::exp (-1.0 / (seconds * fs)); }
    void set (dsp::SmoothedParam& s, double v) noexcept
    {
        if (snap)
            s.setCurrent (v);
        else
            s.setTarget (v);
    }

    double fs = 44100.0, fastUp = 0.0, fastDown = 0.0, slowBoth = 0.0, smooth = 0.0, fast = 0.0, slow = 0.0, ramp = 0.0, gain = 0.0;
    int guard = 0, quiet = 0, counter = 0, wait = 0;
    bool primed = true, snap = true;
    dsp::FractionalDelay line[2];
    dsp::SvfFilter lp[2];
    dsp::SmoothedParam depth, filterOn, mix, out;
};
} // namespace ofx::swell
