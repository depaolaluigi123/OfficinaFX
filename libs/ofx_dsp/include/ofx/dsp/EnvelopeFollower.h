// OfficinaFX - peak / RMS envelope follower with attack and release. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

namespace ofx::dsp
{
/** One-pole attack/release follower. Peak mode follows |x|; RMS mode follows x^2 and returns its
    square root. The time constants are the 63% (1 - 1/e) times of the one-pole smoothing. */
class EnvelopeFollower
{
public:
    enum class Mode { Peak, Rms };

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        update();
        reset();
    }

    void setMode (Mode m) noexcept { mode = m; }
    void setAttackMs (double ms) noexcept { attackMs = ms; update(); }
    void setReleaseMs (double ms) noexcept { releaseMs = ms; update(); }
    void reset() noexcept { state = 0.0; }

    /** Returns the envelope as a linear amplitude. */
    double process (double x) noexcept
    {
        const double in = mode == Mode::Peak ? std::abs (x) : x * x;
        const double coeff = in > state ? attackCoeff : releaseCoeff;
        state = in + coeff * (state - in);
        if (state < 1.0e-30)
            state = 0.0;
        return mode == Mode::Peak ? state : std::sqrt (state);
    }

    /** Same, in dB (floored at kMinDb). */
    double processDb (double x) noexcept { return gainToDb (process (x)); }

private:
    void update() noexcept
    {
        attackCoeff = timeToCoefficient (attackMs, fs);
        releaseCoeff = timeToCoefficient (releaseMs, fs);
    }

    double fs = 44100.0, attackMs = 10.0, releaseMs = 100.0, attackCoeff = 0.0, releaseCoeff = 0.0, state = 0.0;
    Mode mode = Mode::Peak;
};
} // namespace ofx::dsp
