// OfficinaFX - Density Waveshaper transfer function. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>

namespace ofx::loudnesswaveshaper
{
/** Odd polynomial transfer curves on [-1, 1], all with s(0) = 0, s(1) = 1, s'(x) >= 0, s'(0) > 1:
      rounder  (3x - x^3) / 2             slope 1.5 at 0, flat at +-1
      lifting  (15x - 10x^3 + 3x^5) / 8   slope 1.875 at 0, flat at +-1 with zero curvature
      gentle   (5x - x^5) / 4             slope 1.25 at 0, rounds only the very top
    `k` in [-1, 1] morphs the middle curve towards "lifting" (k < 0, more low-level lift) or towards
    "gentle" (k > 0, rounding concentrated on the peaks). A convex mix of monotonic curves is monotonic. */
inline double shaperCurve (double x, double k) noexcept
{
    const double x2 = x * x;
    const double mid = 0.5 * x * (3.0 - x2);
    if (k < 0.0)
    {
        const double lift = x * (15.0 - x2 * (10.0 - 3.0 * x2)) * 0.125;
        return mid + (-k) * (lift - mid);
    }
    const double gentle = 0.25 * x * (5.0 - x2 * x2);
    return mid + k * (gentle - mid);
}

/** y = (1 - e) x + e s(x) for |x| <= 1, and (1 - e) x + e sign(x) beyond (|y| <= 1 for |x| <= 1, monotonic). */
inline double shaperTransfer (double x, double effect, double k) noexcept
{
    const double xc = std::clamp (x, -1.0, 1.0);
    const double s = shaperCurve (xc, k);
    return x + effect * (s - x);
}
} // namespace ofx::loudnesswaveshaper
