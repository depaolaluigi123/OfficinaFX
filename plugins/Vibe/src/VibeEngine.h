// Officina Vibe - engine: an oscillator lights a lamp with inertia; its light moves four first order all-pass stages
// with staggered corners. No allocation, no latency.
#pragma once

#include "VibeIds.h"

#include <ofx/dsp/Math.h>
#include <ofx/dsp/SmoothedParam.h>

#include <algorithm>
#include <cmath>
#include <complex>

namespace ofx::vibe
{
struct Params
{
    int mode = kChorus;
    double hz = 2.236, intensity = 0.7, asymmetry = 0.5, inertia = 1.0, centre = 0.0, spread = 1.0, feedback = 0.0,
           drive = 0.0, phaseDeg = 0.0, mix = 1.0, volume = 1.0;
    bool mono = false, lock = false; ///< lock: take the oscillator phase from `position` (cycles)
    double position = 0.0;
};

/** Corner of stage `s` in Hz for a lamp brightness 0..1. */
inline double stageHz (int s, double lamp, double intensity, double centre, double spread) noexcept
{
    static constexpr double corner[4] = { 90.0, 260.0, 900.0, 3200.0 };
    static const double middle = std::pow (90.0 * 260.0 * 900.0 * 3200.0, 0.25);
    return middle * std::pow (corner[s] / middle, spread) * std::pow (2.0, centre + intensity * 2.5 * (lamp - 0.35));
}

inline double allPassCoefficient (double fs, double hz) noexcept
{
    const double g = std::tan (dsp::kPi * std::clamp (hz, 5.0, 0.45 * fs) / fs);
    return (g - 1.0) / (g + 1.0);
}

/** Response (dB) of the effect with the stages at the given brightness, without drive and feedback; for drawing. */
inline double responseDb (const Params& p, double lamp, double fs, double hz) noexcept
{
    const auto z = std::polar (1.0, -dsp::kTwoPi * hz / fs);
    std::complex<double> h { 1.0, 0.0 };
    for (int s = 0; s < 4; ++s)
    {
        const double a = allPassCoefficient (fs, stageHz (s, lamp, p.intensity, p.centre, p.spread));
        h *= (a + z) / (1.0 + a * z);
    }
    h /= 1.0 - p.feedback * h * z;
    if (p.mode == kChorus)
        h = 0.62 * (1.0 + h);
    return 20.0 * std::log10 (std::abs ((1.0 - p.mix) + p.mix * h) + 1.0e-6);
}

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto* s : { &intensity, &centre, &spread, &feedback, &drive, &phaseOffset, &vibrato, &mix, &volume })
            s->prepare (fs, 20.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : z)
            for (auto& v : c)
                v = 0.0;
        cycle = 0.0;
        lamp[0] = lamp[1] = 0.0;
        last[0] = last[1] = 0.0;
        counter = 0;
        snap = true;
    }

    double brightness (int channel) const noexcept { return lamp[channel]; }

    void process (const Params& p, float* l, float* r, int n) noexcept
    {
        set (intensity, p.intensity);
        set (centre, p.centre);
        set (spread, p.spread);
        set (feedback, p.feedback);
        set (drive, p.drive);
        set (phaseOffset, p.phaseDeg / 360.0);
        set (vibrato, p.mode == kVibrato ? 1.0 : 0.0);
        set (mix, p.mix);
        set (volume, p.volume);
        snap = false;
        const double rise = 1.0 - std::exp (-1.0 / (std::max (1.0e-4, 0.012 * p.inertia) * fs));
        const double fall = 1.0 - std::exp (-1.0 / (std::max (1.0e-4, 0.035 * p.inertia) * fs));
        const double shape = 1.0 + 1.6 * p.asymmetry;
        if (p.lock)
            cycle = p.position - std::floor (p.position);
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double in = intensity.next(), ce = centre.next(), sp = spread.next(), fb = feedback.next(), dr = drive.next(),
                         off = phaseOffset.next(), vib = vibrato.next(), m = mix.next(), g = volume.next();
            for (int c = 0; c < 2; ++c)
            {
                const double light = std::pow (std::max (0.0, 0.5 + 0.5 * std::sin (dsp::kTwoPi * (cycle + off * c))), shape);
                lamp[c] += (light > lamp[c] ? rise : fall) * (light - lamp[c]);
                if (counter == 0)
                    for (int s = 0; s < 4; ++s)
                        coeff[c][s] = allPassCoefficient (fs, stageHz (s, lamp[c], in, ce, sp));
            }
            counter = (counter + 1) & 7;
            cycle += p.hz / fs;
            cycle -= std::floor (cycle);

            double x[2] = { std::isfinite (ch[0][i]) ? std::clamp ((double) ch[0][i], -32.0, 32.0) : 0.0,
                            std::isfinite (ch[1][i]) ? std::clamp ((double) ch[1][i], -32.0, 32.0) : 0.0 };
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                double v = x[c];
                if (dr > 0.0)
                    v += dr * (std::tanh ((1.0 + 4.0 * dr) * v) / std::sqrt (1.0 + 4.0 * dr) - v);
                double y = v + fb * last[c];
                for (int s = 0; s < 4; ++s)
                {
                    const double a = coeff[c][s], out = a * y + z[c][s];
                    z[c][s] = y - a * out;
                    if (std::abs (z[c][s]) < 1.0e-20)
                        z[c][s] = 0.0;
                    y = out;
                }
                last[c] = y;
                const double both = 0.62 * (v + y);
                const double wet = both + vib * (y - both);
                o[c] = (x[c] + m * (wet - x[c])) * g;
            }
            if (p.mono)
                o[0] = o[1] = 0.5 * (o[0] + o[1]);
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1]))
            {
                reset();
                o[0] = o[1] = 0.0;
            }
            ch[0][i] = (float) std::clamp (o[0], -32.0, 32.0);
            ch[1][i] = (float) std::clamp (o[1], -32.0, 32.0);
        }
    }

private:
    void set (dsp::SmoothedParam& s, double v) noexcept
    {
        if (snap)
            s.setCurrent (v);
        else
            s.setTarget (v);
    }

    double fs = 44100.0, cycle = 0.0, lamp[2] = {}, last[2] = {}, z[2][4] = {}, coeff[2][4] = {};
    int counter = 0;
    bool snap = true;
    dsp::SmoothedParam intensity, centre, spread, feedback, drive, phaseOffset, vibrato, mix, volume;
};
} // namespace ofx::vibe
