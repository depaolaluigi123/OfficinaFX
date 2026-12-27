// OfficinaFX Rig Chain - two-head delay line pitch shifter. GPLv3.
#pragma once

#include <ofx/dsp/FractionalDelay.h>

#include <cmath>

namespace ofx::rigchain
{
/** Two read heads sweep a window of the delay line and are cross-faded (sin^2, constant sum).
    The mean delay of the output is `base` + half the window. */
class GrainShifter
{
public:
    void prepare (double fs, double maxBaseSeconds, double windowSeconds)
    {
        window = windowSeconds * fs;
        line.prepare ((int) ((maxBaseSeconds + 2.0 * windowSeconds) * fs) + 8);
        reset();
    }
    void reset() noexcept
    {
        line.reset();
        phase = 0.0;
    }
    /** Shorter window for short delays; call with a smoothed value. */
    void setWindow (double samples) noexcept { window = std::max (32.0, samples); }
    double getWindow() const noexcept { return window; }

    double process (double x, double base, double ratio) noexcept
    {
        line.write (x);
        const double p2 = phase < 0.5 ? phase + 0.5 : phase - 0.5;
        const double s = std::sin (3.14159265358979323846 * phase);
        const double w = s * s;
        const double y = w * line.read (base + 1.0 + phase * window) + (1.0 - w) * line.read (base + 1.0 + p2 * window);
        line.advance();
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        return y;
    }

private:
    dsp::FractionalDelay line;
    double window = 1000.0, phase = 0.0;
};
} // namespace ofx::rigchain
