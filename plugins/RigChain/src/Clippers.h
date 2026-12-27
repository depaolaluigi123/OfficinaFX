// OfficinaFX Rig Chain - asymmetric clipping curves, anti-aliased with their integrals. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>

namespace ofx::rigchain
{
/** Each side bends towards its own ceiling: a soft curve (gradual, or more gradual still) blended with
    a sharp edge. */
struct ClipCurve
{
    double up = 1.0, down = 1.0; ///< ceilings of the positive and negative side
    double hard = 0.0;           ///< 0 = soft knee .. 1 = sharp edge
    bool gradual = false;        ///< the more gradual of the two soft curves

    double operator() (double u) const noexcept
    {
        const double lim = u >= 0.0 ? up : down;
        if (gradual && hard == 0.0)
            return lim * u / (lim + std::abs (u));
        const double z = u / lim;
        const double soft = gradual ? z / (1.0 + std::abs (z)) : z / std::sqrt (1.0 + z * z);
        return lim * (soft + hard * (std::clamp (z, -1.0, 1.0) - soft));
    }
    double integral (double u) const noexcept
    {
        const double lim = u >= 0.0 ? up : down, a = std::abs (u / lim);
        const double soft = gradual ? a - std::log (1.0 + a) : std::sqrt (1.0 + a * a) - 1.0;
        const double edge = a < 1.0 ? 0.5 * a * a : a - 0.5;
        return lim * lim * (soft + hard * (edge - soft));
    }
};

/** One clipper: the mean of the curve between the last input and this one. */
struct Clipper
{
    double last = 0.0, sum = 0.0;
    double next (const ClipCurve& curve, double u) noexcept
    {
        const double now = curve.integral (u), d = u - last;
        const double y = std::abs (d) > 1.0e-6 ? (now - sum) / d : curve (0.5 * (u + last));
        last = u;
        sum = now;
        return y;
    }
};
} // namespace ofx::rigchain
