// OfficinaFX - Preamp Colour: transfer curves, character tables and drift values. GPLv3.
#pragma once

#include "PreampIds.h"

#include <ofx/dsp/Biquad.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ofx::preamp
{
// ------------------------------------------------------------------------------------------ curves
/** Odd, monotonic, C2 curve: s(0) = 0, slope 1.875 at 0, s(+-1) = +-1 with zero slope and curvature, sign beyond. */
inline double polyShape (double e) noexcept
{
    const double a = std::min (std::abs (e), 1.0);
    const double a2 = a * a;
    return std::copysign (a * (15.0 - a2 * (10.0 - 3.0 * a2)) * 0.125, e);
}

/** Even bump e^2 (1 - e^2)^3 on |e| <= 1, zero beyond (second harmonic source). */
inline double evenBump (double e) noexcept
{
    const double a = std::min (std::abs (e), 1.0);
    const double a2 = a * a;
    const double q = 1.0 - a2;
    return a2 * q * q * q;
}

/** poly + 0.24 bump: asymmetric, monotonic (the bump coefficient must stay below 0.3125). */
inline double shapeLowWarm (double e) noexcept
{
    return polyShape (e) + 0.24 * evenBump (e);
}

/** tanh (1.7 e) / tanh (1.7); 1 / tanh (1.7) = 1.0690509975012925. */
inline double shapeTape (double e) noexcept
{
    return std::tanh (1.7 * e) * 1.0690509975012925;
}

inline double shapeMidForward (double e) noexcept
{
    return polyShape (e);
}

/** Hard clip of 1.875 e at +-1 with a quadratic knee between 0.9 and 1.1 (continuous value and slope). */
inline double shapeClipper (double e) noexcept
{
    const double u = 1.875 * std::abs (e);
    double v = u;
    if (u >= 1.1)
        v = 1.0;
    else if (u > 0.9)
        v = u - (u - 0.9) * (u - 0.9) * 2.5;
    return std::copysign (v, e);
}

/** 0.75 (poly + 0.1 bump) + 0.25 clamped e: a little second harmonic, softer than poly alone. */
inline double shapeBrightFirm (double e) noexcept
{
    return 0.75 * (polyShape (e) + 0.1 * evenBump (e)) + 0.25 * std::clamp (e, -1.0, 1.0);
}

inline double shapeFor (int style, double e) noexcept
{
    switch (style)
    {
        case kLowWarm: return shapeLowWarm (e);
        case kTape: return shapeTape (e);
        case kClipper: return shapeClipper (e);
        case kBrightFirm: return shapeBrightFirm (e);
        default: return shapeMidForward (e);
    }
}

// ------------------------------------------------------------------------------------------ characters
struct VoiceDef
{
    dsp::BiquadType type;
    double freq, q, gainDb; ///< gainDb is the gain at colour 100 % (0 = unused slot)
};

struct StyleDef
{
    bool hasPre;
    dsp::BiquadType preType;
    double preFreq, preQ, preGainDb;
    VoiceDef voice[2];
};

inline constexpr double kShelfQ = 0.7071067811865476;

inline constexpr StyleDef kStyleDefs[kNumStyles] = {
    // Low Warm: lows drive the curve more; warm low mids, slightly darker top
    { true, dsp::BiquadType::LowShelf, 200.0, kShelfQ, 5.0,
      { { dsp::BiquadType::Peak, 120.0, 0.7, 1.0 }, { dsp::BiquadType::HighShelf, 10000.0, kShelfQ, -0.6 } } },
    // Tape: highs soften as the level rises; low bump, rolled-off top
    { true, dsp::BiquadType::HighShelf, 5000.0, kShelfQ, 6.0,
      { { dsp::BiquadType::Peak, 80.0, 0.9, 1.2 }, { dsp::BiquadType::HighShelf, 12000.0, kShelfQ, -1.8 } } },
    // Mid Forward: upper mids drive the curve more; forward mids
    { true, dsp::BiquadType::Peak, 2500.0, 0.6, 4.0,
      { { dsp::BiquadType::Peak, 3000.0, 0.6, 1.0 }, { dsp::BiquadType::HighShelf, 12000.0, kShelfQ, 0.0 } } },
    // Clipper: no weighting, no voicing
    { false, dsp::BiquadType::Peak, 1000.0, 0.7, 0.0,
      { { dsp::BiquadType::Peak, 1000.0, 0.7, 0.0 }, { dsp::BiquadType::HighShelf, 12000.0, kShelfQ, 0.0 } } },
    // Bright Firm: a little air
    { false, dsp::BiquadType::Peak, 1000.0, 0.7, 0.0,
      { { dsp::BiquadType::Peak, 1000.0, 0.7, 0.0 }, { dsp::BiquadType::HighShelf, 12000.0, kShelfQ, 0.9 } } },
};

inline const StyleDef& styleDef (int style) noexcept
{
    return kStyleDefs[std::clamp (style, 0, (int) kNumStyles - 1)];
}

/** Exact inverse of a biquad: numerator and denominator swapped (renormalised). Valid while the zeros of the
    original are inside the unit circle, which holds for peak and shelf sections. */
inline dsp::BiquadCoeffs invertCoeffs (const dsp::BiquadCoeffs& c) noexcept
{
    const double inv = 1.0 / c.b0;
    dsp::BiquadCoeffs r;
    r.b0 = inv;
    r.b1 = c.a1 * inv;
    r.b2 = c.a2 * inv;
    r.a1 = c.b1 * inv;
    r.a2 = c.b2 * inv;
    return r;
}

// ------------------------------------------------------------------------------------------ drift
/** Per-channel random values in [-1, 1) derived from the instance seed. */
struct DriftValues
{
    double gain = 0.0;  ///< x 0.4 dB
    double cmul = 0.0;  ///< x 8 % of the colour amount
    double pre = 0.0;   ///< x 6 % of the weighting frequency
    double shelf = 0.0; ///< x 0.3 dB, high shelf at 10 kHz
};

inline std::uint32_t mix32 (std::uint32_t x) noexcept
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline double unitFromHash (std::uint32_t h) noexcept
{
    return (double) (h >> 8) * (2.0 / 16777216.0) - 1.0;
}

inline DriftValues deriveDrift (std::uint32_t seed, int channel) noexcept
{
    const std::uint32_t base = mix32 (seed ^ 0x9e3779b9U) + 0x85ebca6bU * (std::uint32_t) (channel + 1);
    DriftValues v;
    v.gain = unitFromHash (mix32 (base + 1U));
    v.cmul = unitFromHash (mix32 (base + 2U));
    v.pre = unitFromHash (mix32 (base + 3U));
    v.shelf = unitFromHash (mix32 (base + 4U));
    return v;
}

inline constexpr double kDriftGainDb = 0.4;
inline constexpr double kDriftColourMul = 0.08;
inline constexpr double kDriftPreFreq = 0.06;
inline constexpr double kDriftShelfDb = 0.3;
} // namespace ofx::preamp
