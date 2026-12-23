// OfficinaFX - shared DSP utilities. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>

namespace ofx::dsp
{
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;

/** Lowest level reported by any dB conversion. */
inline constexpr double kMinDb = -200.0;

inline double dbToGain (double db) noexcept
{
    return std::pow (10.0, db * 0.05);
}

/** Linear amplitude to dB, floored at kMinDb. */
inline double gainToDb (double gain) noexcept
{
    return gain <= 1.0e-10 ? kMinDb : 20.0 * std::log10 (gain);
}

/** Power (squared amplitude) to dB, floored at kMinDb. */
inline double powerToDb (double power) noexcept
{
    return power <= 1.0e-20 ? kMinDb : 10.0 * std::log10 (power);
}

/** One-pole smoothing coefficient for a time constant given in milliseconds. */
inline double timeToCoefficient (double milliseconds, double sampleRate) noexcept
{
    const double samples = std::max (1.0e-3, milliseconds) * 0.001 * sampleRate;
    return std::exp (-1.0 / samples);
}

inline double flushTiny (double x) noexcept
{
    return std::abs (x) < 1.0e-12 ? 0.0 : x;
}
} // namespace ofx::dsp
