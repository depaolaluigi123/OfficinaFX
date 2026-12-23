// OfficinaFX - linear-ramp parameter smoother. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>

namespace ofx::dsp
{
/** Ramps linearly to each new target over a fixed time. Call next() once per sample. */
class SmoothedParam
{
public:
    void prepare (double sampleRate, double rampMilliseconds) noexcept
    {
        rampSamples = std::max (1, static_cast<int> (std::lround (sampleRate * rampMilliseconds * 0.001)));
        remaining = 0;
        current = target;
    }

    /** Jump to a value without ramping. */
    void setCurrent (double v) noexcept
    {
        current = target = v;
        remaining = 0;
    }

    void setTarget (double v) noexcept
    {
        if (v == target)
            return;
        target = v;
        step = (target - current) / rampSamples;
        remaining = rampSamples;
    }

    double next() noexcept
    {
        if (remaining > 0)
        {
            current += step;
            if (--remaining == 0)
                current = target;
        }
        return current;
    }

    double getCurrent() const noexcept { return current; }
    double getTarget() const noexcept { return target; }
    bool isSmoothing() const noexcept { return remaining > 0; }

private:
    double current = 0.0, target = 0.0, step = 0.0;
    int rampSamples = 1, remaining = 0;
};
} // namespace ofx::dsp
