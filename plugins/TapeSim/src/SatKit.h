// OfficinaFX - small DSP helpers shared (by copy) between the saturation/colour plugins. GPLv3.
// Everything here is written from public techniques (first-order sections, xorshift noise).
#pragma once

#include <ofx/core/ParamHelpers.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <complex>

namespace ofxsat
{
using ofx::dsp::kPi;
using ofx::dsp::kTwoPi;

/** Replaces NaN/Inf by 0. */
inline double finiteOrZero (double x) noexcept
{
    return std::isfinite (x) ? x : 0.0;
}

/** Last-resort output protection: transparent up to |x| = 24 (+27.6 dBFS), then bends smoothly to +-40.
    Never reached by normal material; keeps pathological settings (huge gain on full-scale DC) bounded. */
inline double safetyClip (double x) noexcept
{
    const double a = std::abs (x);
    if (a <= 24.0)
        return x;
    const double y = 24.0 + 16.0 * std::tanh ((a - 24.0) / 16.0);
    return x < 0.0 ? -y : y;
}

/** u / (1 + |u|^p)^(1/p): unit slope at 0, |y| < 1, for the knees p = 1.5 (index 0), 2 (1) and 3 (2). */
inline double softCurve (double u, int kneeIndex) noexcept
{
    const double a = std::abs (u);
    switch (kneeIndex)
    {
        case 0:
        {
            const double c = std::cbrt (1.0 + a * std::sqrt (a));
            return u / (c * c);
        }
        case 1: return u / std::sqrt (1.0 + a * a);
        default: return u / std::cbrt (1.0 + a * a * a);
    }
}

/** Deterministic xorshift white noise generator (audio-thread safe, no allocation). */
struct Rng
{
    uint32_t s = 0x2545F491u;
    explicit Rng (uint32_t seed = 0x2545F491u) noexcept : s (seed != 0 ? seed : 1u) {}
    uint32_t nextU32() noexcept
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    /** uniform in [-1, 1) */
    double white() noexcept { return (double) nextU32() / 2147483648.0 - 1.0; }
    /** uniform in [0, 1) */
    double uni() noexcept { return (double) nextU32() / 4294967296.0; }
};

/** One-pole low-pass (state in double). */
struct OnePoleLp
{
    double a = 0.0, z = 0.0;
    void setCutoff (double hz, double fs) noexcept { a = std::exp (-kTwoPi * std::min (hz, 0.49 * fs) / fs); }
    void setTimeMs (double ms, double fs) noexcept { a = std::exp (-1.0 / (std::max (1.0e-3, ms) * 1.0e-3 * fs)); }
    void reset (double v = 0.0) noexcept { z = v; }
    double process (double x) noexcept
    {
        z = a * z + (1.0 - a) * x;
        return z;
    }
};

/** First-order DC blocker. */
struct DcBlock
{
    double r = 0.999, x1 = 0.0, y1 = 0.0;
    void prepare (double fs, double hz = 5.0) noexcept
    {
        r = std::exp (-kTwoPi * hz / fs);
        reset();
    }
    void reset() noexcept { x1 = y1 = 0.0; }
    double process (double x) noexcept
    {
        const double y = x - x1 + r * y1;
        x1 = x;
        y1 = std::abs (y) < 1.0e-18 ? 0.0 : y;
        return y;
    }
};

/** Digital first-order section that reproduces the magnitude of the analogue prototype
    H(s) = (1 + s tauZ) / (1 + s tauP) at DC (exactly 1) and at one upper frequency (18 kHz by default), with the pole mapped
    by matched-z (a1 = -exp(-T/tauP)). The zero is placed by solving the two constraints, so it stays
    inside the unit circle for any sample rate (the section is minimum phase and its inverse is stable).
    This avoids the strong bilinear frequency warping near Nyquist. tauZ = 0 gives a plain one-pole low-pass. */
struct Matched1
{
    double b0 = 1.0, b1 = 0.0, a1 = 0.0;
    double x1 = 0.0, y1 = 0.0;

    static double analogMagnitude (double tauZ, double tauP, double hz) noexcept
    {
        const double w = kTwoPi * hz;
        return std::sqrt ((1.0 + w * w * tauZ * tauZ) / (1.0 + w * w * tauP * tauP));
    }

    /** Matches DC exactly and the analogue magnitude at `matchHz` (default: 18 kHz, or 0.45 fs when lower). Falls
        back to matching at Nyquist when no stable solution exists for that frequency. */
    void design (double tauZ, double tauP, double fs, double matchHz = 18000.0) noexcept
    {
        a1 = -std::exp (-1.0 / (tauP * fs));
        const double s = 1.0 + a1;
        const double fm = std::min (matchHz, 0.45 * fs);
        const double w = kTwoPi * fm / fs;
        const double gm = analogMagnitude (tauZ, tauP, fm);
        const double c = std::cos (w);
        const std::complex<double> den = 1.0 + a1 * std::polar (1.0, -w);
        const double m2 = gm * gm * std::norm (den);
        const double disc = s * s - 2.0 * (s * s - m2) / (1.0 - c);
        double u;
        if (disc >= 0.0 && (u = 0.5 * (s + std::sqrt (disc))) > 0.5 * s)
        {
            b0 = u;
            b1 = s - u;
            return;
        }
        const double gN = analogMagnitude (tauZ, tauP, 0.5 * fs);
        b0 = (s + gN * (1.0 - a1)) * 0.5;
        b1 = (s - gN * (1.0 - a1)) * 0.5;
    }

    void reset() noexcept { x1 = y1 = 0.0; }

    double process (double x) noexcept
    {
        const double y = b0 * x + b1 * x1 - a1 * y1;
        x1 = x;
        y1 = std::abs (y) < 1.0e-18 ? 0.0 : y;
        return y;
    }

    /** Exact inverse of process() (stable because the zero is inside the unit circle). */
    double processInverse (double y) noexcept
    {
        const double x = (y + a1 * x1 - b1 * y1) / b0;
        // here x1 holds the previous *output* and y1 the previous *input* of the inverse
        x1 = y;
        y1 = std::abs (x) < 1.0e-18 ? 0.0 : x;
        return x;
    }

    std::complex<double> response (double hz, double fs) const noexcept
    {
        const std::complex<double> z1 = std::polar (1.0, -kTwoPi * hz / fs);
        return (b0 + b1 * z1) / (1.0 + a1 * z1);
    }
};
} // namespace ofxsat
