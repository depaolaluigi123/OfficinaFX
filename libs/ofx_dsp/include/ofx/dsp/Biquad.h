// OfficinaFX - biquad filter (RBJ "Audio EQ Cookbook" formulas). GPLv3.
#pragma once

#include <cmath>

namespace ofx::dsp
{
enum class BiquadType
{
    LowPass,
    HighPass,
    BandPass, // constant 0 dB peak gain
    Notch,
    Peak,
    LowShelf,
    HighShelf
};

/** Normalised coefficients (a0 == 1), kept in double precision. */
struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

/** gainDb is used by Peak and the shelves only. Frequency is clamped below Nyquist. */
BiquadCoeffs makeBiquadCoeffs (BiquadType type, double sampleRate, double frequency,
                               double q, double gainDb = 0.0);

/** Transposed Direct Form II. */
class Biquad
{
public:
    void setCoeffs (const BiquadCoeffs& c) noexcept { coeffs = c; }
    const BiquadCoeffs& getCoeffs() const noexcept { return coeffs; }
    void reset() noexcept { z1 = z2 = 0.0; }

    double process (double x) noexcept
    {
        const double y = coeffs.b0 * x + z1;
        z1 = coeffs.b1 * x - coeffs.a1 * y + z2;
        z2 = coeffs.b2 * x - coeffs.a2 * y;
        return y;
    }

private:
    BiquadCoeffs coeffs;
    double z1 = 0.0, z2 = 0.0;
};

/** Magnitude (linear) of the filter's frequency response at `hz`. Use it to draw EQ curves. */
inline double biquadMagnitude (const BiquadCoeffs& c, double sampleRate, double hz) noexcept
{
    const double w = 6.283185307179586 * hz / sampleRate;
    const double cw = std::cos (w), sw = std::sin (w), c2 = std::cos (2.0 * w), s2 = std::sin (2.0 * w);
    const double nr = c.b0 + c.b1 * cw + c.b2 * c2, ni = -(c.b1 * sw + c.b2 * s2);
    const double dr = 1.0 + c.a1 * cw + c.a2 * c2, di = -(c.a1 * sw + c.a2 * s2);
    const double den = dr * dr + di * di;
    return den <= 0.0 ? 0.0 : std::sqrt ((nr * nr + ni * ni) / den);
}
} // namespace ofx::dsp
