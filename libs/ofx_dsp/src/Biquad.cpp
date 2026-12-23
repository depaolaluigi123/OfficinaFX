#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::dsp
{
BiquadCoeffs makeBiquadCoeffs (BiquadType type, double sampleRate, double frequency,
                               double q, double gainDb)
{
    const double f = std::clamp (frequency, 1.0, 0.45 * sampleRate);
    const double qq = std::max (q, 1.0e-3);
    const double w0 = kTwoPi * f / sampleRate;
    const double cw = std::cos (w0);
    const double sw = std::sin (w0);
    const double alpha = sw / (2.0 * qq);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double sqrtA2alpha = 2.0 * std::sqrt (A) * alpha;

    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

    switch (type)
    {
        case BiquadType::LowPass:
            b0 = (1.0 - cw) * 0.5; b1 = 1.0 - cw; b2 = b0;
            a0 = 1.0 + alpha; a1 = -2.0 * cw; a2 = 1.0 - alpha;
            break;
        case BiquadType::HighPass:
            b0 = (1.0 + cw) * 0.5; b1 = -(1.0 + cw); b2 = b0;
            a0 = 1.0 + alpha; a1 = -2.0 * cw; a2 = 1.0 - alpha;
            break;
        case BiquadType::BandPass:
            b0 = alpha; b1 = 0.0; b2 = -alpha;
            a0 = 1.0 + alpha; a1 = -2.0 * cw; a2 = 1.0 - alpha;
            break;
        case BiquadType::Notch:
            b0 = 1.0; b1 = -2.0 * cw; b2 = 1.0;
            a0 = 1.0 + alpha; a1 = -2.0 * cw; a2 = 1.0 - alpha;
            break;
        case BiquadType::Peak:
            b0 = 1.0 + alpha * A; b1 = -2.0 * cw; b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A; a1 = -2.0 * cw; a2 = 1.0 - alpha / A;
            break;
        case BiquadType::LowShelf:
            b0 = A * ((A + 1.0) - (A - 1.0) * cw + sqrtA2alpha);
            b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cw);
            b2 = A * ((A + 1.0) - (A - 1.0) * cw - sqrtA2alpha);
            a0 = (A + 1.0) + (A - 1.0) * cw + sqrtA2alpha;
            a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cw);
            a2 = (A + 1.0) + (A - 1.0) * cw - sqrtA2alpha;
            break;
        case BiquadType::HighShelf:
            b0 = A * ((A + 1.0) + (A - 1.0) * cw + sqrtA2alpha);
            b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
            b2 = A * ((A + 1.0) + (A - 1.0) * cw - sqrtA2alpha);
            a0 = (A + 1.0) - (A - 1.0) * cw + sqrtA2alpha;
            a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw);
            a2 = (A + 1.0) - (A - 1.0) * cw - sqrtA2alpha;
            break;
    }

    const double inv = 1.0 / a0;
    BiquadCoeffs c;
    c.b0 = b0 * inv;
    c.b1 = b1 * inv;
    c.b2 = b2 * inv;
    c.a1 = a1 * inv;
    c.a2 = a2 * inv;
    return c;
}
} // namespace ofx::dsp
