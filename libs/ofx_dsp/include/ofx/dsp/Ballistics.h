// OfficinaFX - gain smoothing with separate attack/release. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

namespace ofx::dsp
{
/** One step of gain smoothing in the dB domain.

    state/target are signed gain changes in dB. The "grow" coefficient is used while the
    magnitude of the effect increases (|target| > |state|), the "shrink" coefficient while it
    decreases. For a compressor grow = attack, shrink = release; for a gate grow = closing
    (release) and shrink = opening (attack). Coefficients come from timeToCoefficient(). */
inline double smoothGainDb (double state, double target, double growCoeff, double shrinkCoeff) noexcept
{
    const double a = std::abs (target) > std::abs (state) ? growCoeff : shrinkCoeff;
    return flushTiny (a * state + (1.0 - a) * target);
}
} // namespace ofx::dsp
