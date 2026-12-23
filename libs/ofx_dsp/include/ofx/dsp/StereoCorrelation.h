// OfficinaFX - running stereo correlation (phase correlation meter data). GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

namespace ofx::dsp
{
/** Smoothed correlation coefficient of L and R: +1 mono, 0 uncorrelated, -1 out of phase.
    c = E[LR] / sqrt(E[LL] E[RR]) with one-pole averages (default time constant 300 ms). */
class StereoCorrelation
{
public:
    void prepare (double sampleRate, double timeConstantMs = 300.0) noexcept
    {
        coeff = timeToCoefficient (timeConstantMs, sampleRate);
        reset();
    }

    void reset() noexcept { ll = rr = lr = 0.0; }

    void process (const float* left, const float* right, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const double l = left[i], r = right[i];
            ll = coeff * ll + (1.0 - coeff) * l * l;
            rr = coeff * rr + (1.0 - coeff) * r * r;
            lr = coeff * lr + (1.0 - coeff) * l * r;
        }
        if (ll < 1.0e-30) ll = 0.0;
        if (rr < 1.0e-30) rr = 0.0;
        if (std::abs (lr) < 1.0e-30) lr = 0.0;
    }

    /** -1 .. +1 (0 when there is no signal). */
    double get() const noexcept
    {
        const double d = std::sqrt (ll * rr);
        return d < 1.0e-15 ? 0.0 : std::clamp (lr / d, -1.0, 1.0);
    }

private:
    double coeff = 0.999, ll = 0.0, rr = 0.0, lr = 0.0;
};
} // namespace ofx::dsp
