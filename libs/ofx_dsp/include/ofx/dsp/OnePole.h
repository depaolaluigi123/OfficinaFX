// OfficinaFX - one-pole low-pass smoother/filter. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

namespace ofx::dsp
{
class OnePole
{
public:
    void setTimeMs (double milliseconds, double sampleRate) noexcept
    {
        coeff = timeToCoefficient (milliseconds, sampleRate);
    }

    void setCutoff (double frequency, double sampleRate) noexcept
    {
        coeff = std::exp (-kTwoPi * frequency / sampleRate);
    }

    void reset (double value = 0.0) noexcept { state = value; }

    double process (double x) noexcept
    {
        state = coeff * state + (1.0 - coeff) * x;
        return state;
    }

    double getState() const noexcept { return state; }

private:
    double coeff = 0.0, state = 0.0;
};
} // namespace ofx::dsp
