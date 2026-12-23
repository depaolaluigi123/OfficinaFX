// OfficinaFX - static waveshaping curves with a DC blocker. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

namespace ofx::dsp
{
enum class ShapeType
{
    Tanh,        ///< smooth, odd, saturates at +-1
    SoftClip,    ///< cubic polynomial, reaches +-1 smoothly at |x| = 1.5
    Asymmetric,  ///< different curves for the two half-waves (even harmonics, DC offset)
    HardClip,    ///< clamp to +-1
    Foldback,    ///< reflects the signal at +-1 (triangle folding)
    Arctan       ///< (2/pi) atan(x * pi / 2), gentler knee than tanh
};

/** Memoryless curves. All have unit slope at the origin (so `drive` alone sets how hard the input is
    pushed) and the output is bounded to about +-1 (Foldback: always within +-1). */
inline double shapeSample (ShapeType type, double x) noexcept
{
    switch (type)
    {
        case ShapeType::Tanh: return std::tanh (x);
        case ShapeType::SoftClip:
        {
            // x - 4/27 x^3: slope 1 at 0, reaches +-1 with zero slope at |x| = 1.5
            const double v = std::clamp (x, -1.5, 1.5);
            return v - (4.0 / 27.0) * v * v * v;
        }
        case ShapeType::Asymmetric:
            // positive half-wave: tanh; negative half-wave: exp(x) - 1 (same slope at 0, other curvature)
            return x >= 0.0 ? std::tanh (x) : std::exp (std::max (x, -30.0)) - 1.0;
        case ShapeType::HardClip: return std::clamp (x, -1.0, 1.0);
        case ShapeType::Foldback:
        {
            // triangle fold with period 4 and unit slope: 0 -> 0, 1 -> 1, 2 -> 0, 3 -> -1
            double y = std::fmod (x + 1.0, 4.0);
            if (y < 0.0)
                y += 4.0;
            return y < 2.0 ? y - 1.0 : 3.0 - y;
        }
        case ShapeType::Arctan: return (2.0 / kPi) * std::atan (x * kPi * 0.5);
    }
    return x;
}

/** Waveshaper with input drive (dB), output compensation and a first-order DC blocker (removes the
    offset created by asymmetric curves). */
class Waveshaper
{
public:
    void prepare (double sampleRate) noexcept
    {
        dcCoeff = std::exp (-kTwoPi * 10.0 / sampleRate); // ~10 Hz corner
        reset();
    }

    void reset() noexcept { dcX = dcY = 0.0; }
    void setType (ShapeType t) noexcept { type = t; }
    void setDriveDb (double db) noexcept { drive = dbToGain (db); }
    void setDcBlocker (bool on) noexcept { blockDc = on; }

    double process (double x) noexcept
    {
        const double y = shapeSample (type, x * drive);
        if (! blockDc)
            return y;
        const double out = y - dcX + dcCoeff * dcY;
        dcX = y;
        dcY = out;
        return out;
    }

private:
    ShapeType type = ShapeType::Tanh;
    double drive = 1.0, dcCoeff = 0.999, dcX = 0.0, dcY = 0.0;
    bool blockDc = true;
};
} // namespace ofx::dsp
