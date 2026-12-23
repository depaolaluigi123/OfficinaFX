// DSP building blocks of Officina Filter: resonant state-variable core, comb, formant bank, tables. GPLv3.
#pragma once

#include "FilterIds.h"

#include <cstdint>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::filter
{
inline constexpr int kControlRate = 8; ///< samples between modulation / coefficient updates

/** Tempo-synced note lengths shared by the LFO, the sequencer and the delay (in quarter-note beats). */
inline constexpr int kNumDivisions = 12;
inline constexpr double kDivisionBeats[kNumDivisions] = { 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
inline double divisionBeats (int index) noexcept { return kDivisionBeats[std::clamp (index, 0, kNumDivisions - 1)]; }

/** Index of the sequencer step playing at quarter-note position `ppq`. Odd steps are delayed by `swing` (0..0.75). */
inline int stepIndexAt (double ppq, double stepBeats, int numSteps, double swing) noexcept
{
    const double t = ppq / std::max (1.0e-6, stepBeats);
    const double pair = std::floor (t * 0.5);
    const double f = t * 0.5 - pair;
    const double boundary = 0.5 + 0.4 * std::clamp (swing, 0.0, 0.75);
    const long long step = (long long) pair * 2 + (f >= boundary ? 1 : 0);
    const int n = std::max (1, numSteps);
    return (int) (((step % n) + n) % n);
}

/** Resonance (0..1) to the damping k = 1/Q of the state-variable core. Butterworth at 0, strongly resonant near 1,
    slightly negative (self-oscillating, limited by the soft clipping of the integrators) at the very top. */
inline double resonanceToK (double r) noexcept
{
    r = std::clamp (r, 0.0, 1.0);
    if (r <= 0.95)
        return 1.4142135623730951 * std::pow (0.0177, r);
    const double k95 = 1.4142135623730951 * std::pow (0.0177, 0.95);
    return k95 + (r - 0.95) / 0.05 * (-0.012 - k95);
}

/** Formant frequencies (three per vowel) of five vowels, interpolated by the cutoff (100 Hz = first, 8 kHz = last). */
inline void formantsAt (double cutoffHz, double f[3]) noexcept
{
    static const double table[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 350, 1700, 2700 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
    const double pos = std::clamp (4.0 * std::log (std::max (cutoffHz, 1.0) / 100.0) / std::log (80.0), 0.0, 4.0);
    const int i = std::min (3, (int) pos);
    const double t = pos - i;
    for (int k = 0; k < 3; ++k)
        f[k] = table[i][k] * std::pow (table[i + 1][k] / table[i][k], t);
}

/** Zero-delay-feedback state-variable filter whose integrators are softly limited, so that resonance at
    maximum stays bounded and self-oscillation settles into a stable limit cycle. */
class Svf
{
public:
    void reset() noexcept { ic1 = ic2 = 0.0; }

    void set (double fs, double hz, double kValue) noexcept
    {
        g = std::tan (ofx::dsp::kPi * std::clamp (hz, 10.0, 0.45 * fs) / fs);
        k = kValue;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    /** Runs one sample; returns v1 (band) and v2 (low) through the references. */
    void tick (double v0, double& band, double& low) noexcept
    {
        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = limit (2.0 * v1 - ic1);
        ic2 = limit (2.0 * v2 - ic2);
        band = v1;
        low = v2;
    }

    double getK() const noexcept { return k; }

private:
    static double limit (double x) noexcept
    {
        // linear up to 0.9 (ordinary signals are not coloured), then a smooth knee towards +/-1.4
        const double a = std::abs (x);
        if (a < 1.0e-15)
            return 0.0;
        return a <= 0.9 ? x : std::copysign (0.9 + 0.5 * std::tanh ((a - 0.9) / 0.5), x);
    }
    double g = 0.1, k = 1.4142, a1 = 0.0, a2 = 0.0, a3 = 0.0, ic1 = 0.0, ic2 = 0.0;
};

/** One channel of the filter section: drive, the selected filter, bit reduction. */
class ChannelFilter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        comb.prepare ((int) (fs / 20.0) + 16);
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : svf)
            s.reset();
        comb.reset();
        seed = 0x9e3779b9u;
    }

    struct Params
    {
        int type = kLowPass;
        bool steep = false;     ///< 24 dB/oct
        double cutoff = 1000.0; ///< Hz
        double res = 0.0;       ///< 0..1
        double drive = 0.0;     ///< 0..1
        double crushBits = 16.0;
    };

    void set (const Params& p) noexcept
    {
        params = p;
        const double cut = std::clamp (p.cutoff, 20.0, 0.45 * fs);
        const double k = resonanceToK (p.res);
        driveGain = 1.0 + 7.0 * p.drive * p.drive;
        driveMix = std::min (1.0, p.drive * 5.0);
        comp = std::pow (std::max (k, 0.02) / 1.4142135623730951, 0.3);
        peakGain = 1.0 + 9.0 * p.res;
        crushLevels = p.crushBits >= 15.99 ? 0.0 : std::pow (2.0, std::max (1.0, p.crushBits) - 1.0);
        if (p.type == kFormant)
        {
            double f[3];
            formantsAt (cut, f);
            const double kf = 1.0 / (5.0 + 25.0 * p.res);
            for (int i = 0; i < 3; ++i)
                svf[i].set (fs, f[i], kf);
        }
        else if (p.type == kComb)
        {
            combDelay = std::clamp (fs / cut, 3.0, fs / 20.0);
            combFeedback = 0.97 * p.res;
        }
        else
        {
            svf[0].set (fs, cut, k);
            svf[1].set (fs, cut, k);
        }
    }

    double process (double x) noexcept
    {
        if (driveMix > 0.0)
            x = x + driveMix * (std::tanh (driveGain * x) / std::pow (driveGain, 0.6) - x);
        double y;
        switch (params.type)
        {
            case kComb:
            {
                const double d = comb.read (combDelay - 1.0);
                y = x + combFeedback * d;
                y = ofx::dsp::flushTiny (std::abs (y) > 8.0 ? std::copysign (8.0 * std::tanh (std::abs (y) / 8.0), y) : y);
                comb.write (y);
                comb.advance();
                y *= (1.0 - combFeedback);
                break;
            }
            case kFormant:
            {
                double b, l, sum = 0.0;
                static constexpr double w[3] = { 1.0, 0.7, 0.45 };
                for (int i = 0; i < 3; ++i)
                {
                    svf[i].tick (x, b, l);
                    sum += w[i] * svf[i].getK() * b;
                }
                y = sum;
                break;
            }
            default:
            {
                y = stage (0, x);
                if (params.steep)
                    y = stage (1, y);
                break;
            }
        }
        if (crushLevels > 0.0)
            y = std::round (y * crushLevels) / crushLevels;
        return y;
    }

private:
    double stage (int i, double x) noexcept
    {
        const bool plain = params.type == kLowPass || params.type == kHighPass;
        double in = plain ? x * comp : x;
        if (params.res > 0.97)
        {
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            in += 1.0e-5 * ((double) seed / 2147483648.0 - 1.0); // seeds the oscillation
        }
        double b, l;
        svf[i].tick (in, b, l);
        const double k = svf[i].getK();
        switch (params.type)
        {
            case kLowPass: return l;
            case kHighPass: return in - k * b - l;
            case kBandPass: return k * b;
            case kNotch: return in - k * b;
            default: return in + (peakGain - 1.0) * k * b; // peak
        }
    }

    double fs = 44100.0, driveGain = 1.0, driveMix = 0.0, comp = 1.0, peakGain = 1.0, crushLevels = 0.0;
    double combDelay = 100.0, combFeedback = 0.0;
    uint32_t seed = 1;
    Params params;
    Svf svf[3];
    ofx::dsp::FractionalDelay comb;
};

/** Magnitude response in dB of the selected filter (display only), at the given cutoff and resonance. */
inline double responseDb (int type, bool steep, double cutoff, double res, double fs, double f) noexcept
{
    const double k = resonanceToK (res);
    auto sq = [] (double re, double im) { return std::sqrt (re * re + im * im); };
    if (type == kComb)
    {
        const double D = std::clamp (fs / std::max (cutoff, 20.0), 3.0, fs / 20.0), fb = 0.97 * res;
        const double w = ofx::dsp::kTwoPi * f / fs;
        const double re = 1.0 - fb * std::cos (w * D), im = fb * std::sin (w * D);
        return 20.0 * std::log10 (std::max (1.0e-9, (1.0 - fb) / sq (re, im)));
    }
    if (type == kFormant)
    {
        double fr[3];
        formantsAt (cutoff, fr);
        const double kf = 1.0 / (5.0 + 25.0 * res), w[3] = { 1.0, 0.7, 0.45 };
        double re = 0.0, im = 0.0;
        for (int i = 0; i < 3; ++i)
        {
            const double x = std::tan (ofx::dsp::kPi * f / fs) / std::tan (ofx::dsp::kPi * fr[i] / fs);
            // band-pass kx j / (1 - x^2 + j k x)
            const double dr = 1.0 - x * x, di = kf * x, den = dr * dr + di * di;
            re += w[i] * (kf * x * di) / den;
            im += w[i] * (kf * x * dr) / den;
        }
        return 20.0 * std::log10 (std::max (1.0e-9, sq (re, im)));
    }
    const double g = std::tan (ofx::dsp::kPi * std::clamp (cutoff, 20.0, 0.45 * fs) / fs);
    const double x = std::tan (ofx::dsp::kPi * std::min (f, 0.499 * fs) / fs) / g;
    const double dr = 1.0 - x * x, di = k * x; // 1 - x^2 + j k x
    const double den = std::max (1.0e-12, dr * dr + di * di);
    const double bpRe = (k * x * di) / den, bpIm = (k * x * dr) / den; // k j x / D
    double re = 0.0, im = 0.0;
    switch (type)
    {
        case kLowPass: re = 1.0 / std::sqrt (den); break;
        case kHighPass: re = x * x / std::sqrt (den); break;
        case kBandPass: re = bpRe; im = bpIm; break;
        case kNotch: re = std::abs (dr) / std::sqrt (den); break;
        default: re = 1.0 + 9.0 * res * bpRe; im = 9.0 * res * bpIm; break;
    }
    double mag = sq (re, im);
    if (steep)
        mag *= mag;
    const double comp = std::pow (std::max (k, 0.02) / 1.4142135623730951, 0.3);
    if (type == kLowPass || type == kHighPass)
        mag *= steep ? comp * comp : comp;
    return 20.0 * std::log10 (std::max (1.0e-9, mag));
}
} // namespace ofx::filter

namespace ofx::filter
{
/** Soft output bound: transparent up to +/-12, never beyond +/-15. */
inline double softBound (double x) noexcept
{
    const double a = std::abs (x);
    return a <= 12.0 ? x : std::copysign (12.0 + 3.0 * std::tanh ((a - 12.0) / 3.0), x);
}

/** Keeps the delay feedback bounded: transparent up to 1.5, saturating at 2. */
inline double limitFeedback (double v) noexcept
{
    const double a = std::abs (v);
    return a <= 1.5 ? v : std::copysign (1.5 + 0.5 * std::tanh ((a - 1.5) / 0.5), v);
}
} // namespace ofx::filter
