// OfficinaFX - static gain computer (dB domain, quadratic soft knee). GPLv3.
#pragma once

#include <cmath>

namespace ofx::dsp
{
/** Gain change in dB for input level x (dB). Negative for ratio > 1 (compression),
    positive for ratio < 1 (upward expansion above the threshold).
    ratio >= 50 is treated as infinity. */
inline double compressorGainDb (double x, double threshold, double ratio, double knee) noexcept
{
    const double invRatio = ratio >= 50.0 ? 0.0 : 1.0 / ratio;
    const double slope = invRatio - 1.0;
    const double d = x - threshold;

    if (knee <= 0.0)
        return d > 0.0 ? slope * d : 0.0;

    if (2.0 * d < -knee)
        return 0.0;

    if (2.0 * std::abs (d) <= knee)
    {
        const double t = d + 0.5 * knee;
        return slope * t * t / (2.0 * knee);
    }

    return slope * d;
}
} // namespace ofx::dsp
