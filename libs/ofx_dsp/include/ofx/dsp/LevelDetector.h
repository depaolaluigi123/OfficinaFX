// OfficinaFX - level detector (peak / RMS), output in dB. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

namespace ofx::dsp
{
class LevelDetector
{
public:
    enum class Mode { Peak, Rms };

    /** rmsWindowSeconds: time constant of the running mean of x^2.
        peakDecaySeconds: decay of the peak follower. The peak follower has an instant
        attack and an exponential decay, so that a periodic signal is seen at its crest
        level instead of its instantaneous rectified value. */
    void prepare (double sampleRate, double rmsWindowSeconds = 0.010, double peakDecaySeconds = 0.020)
    {
        rmsCoeff = std::exp (-1.0 / (rmsWindowSeconds * sampleRate));
        peakCoeff = std::exp (-1.0 / (peakDecaySeconds * sampleRate));
        reset();
    }

    void reset() noexcept { peak = 0.0; meanSquare = 0.0; }
    void setMode (Mode m) noexcept { mode = m; }

    /** Returns the detected level in dB (floored at kMinDb). */
    double process (double x) noexcept
    {
        if (mode == Mode::Rms)
        {
            meanSquare = rmsCoeff * meanSquare + (1.0 - rmsCoeff) * x * x;
            if (meanSquare < 1.0e-30)
                meanSquare = 0.0;
            return powerToDb (meanSquare);
        }

        peak = std::max (std::abs (x), peak * peakCoeff);
        if (peak < 1.0e-15)
            peak = 0.0;
        return gainToDb (peak);
    }

private:
    Mode mode = Mode::Peak;
    double rmsCoeff = 0.0, peakCoeff = 0.0;
    double peak = 0.0, meanSquare = 0.0;
};
} // namespace ofx::dsp
