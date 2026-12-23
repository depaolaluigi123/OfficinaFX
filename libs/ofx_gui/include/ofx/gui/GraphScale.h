// OfficinaFX - value <-> pixel mapping helpers for graphs. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>

namespace ofx::gui
{
/** Logarithmic axis (frequency): lo and hi in Hz, both > 0. */
struct LogScale
{
    double lo = 20.0, hi = 20000.0;

    float toNorm (double v) const noexcept
    {
        return (float) (std::log (std::max (v, lo * 0.001) / lo) / std::log (hi / lo));
    }
    double fromNorm (float n) const noexcept { return lo * std::pow (hi / lo, (double) n); }
};

/** Linear axis (dB, percent...). */
struct LinearScale
{
    double lo = -24.0, hi = 24.0;

    float toNorm (double v) const noexcept { return (float) ((v - lo) / (hi - lo)); }
    double fromNorm (float n) const noexcept { return lo + (double) n * (hi - lo); }
};
} // namespace ofx::gui
