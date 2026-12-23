// Building blocks of the frequency shifter: IIR Hilbert pair, band-limited carriers, feedback saturation.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::fshift
{
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;

/** Coefficients of the all-pass sections (a - z^-2) / (1 - a z^-2) of a 90 degree pair. They come from an elliptic
    half-band design (transition width tr = 2 * edge, in cycles per sample) whose poles are turned by a quarter of
    the sampling rate. Section c = 0, 2, 4... belongs to branch 0, c = 1, 3, 5... to branch 1. */
inline std::vector<double> hilbertCoefficients (int numSections, double edgeNormalised)
{
    const double tr = 2.0 * edgeNormalised;
    const double t = std::tan ((1.0 - 2.0 * tr) * kPi / 4.0);
    const double k = t * t;
    const double kk = std::pow (1.0 - k * k, 0.25);
    const double e = 0.5 * (1.0 - kk) / (1.0 + kk);
    const double e4 = e * e * e * e;
    const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    const int order = 2 * numSections + 1;

    std::vector<double> a;
    for (int c = 1; c <= numSections; ++c)
    {
        double num = 0.0, den = 0.0;
        for (int i = 0; i < 12; ++i)
            num += (i % 2 != 0 ? -1.0 : 1.0) * std::pow (q, (double) (i * (i + 1)))
                   * std::sin ((double) (2 * i + 1) * (double) c * kPi / (double) order);
        num *= 2.0 * std::pow (q, 0.25);
        for (int i = 1; i < 12; ++i)
            den += (i % 2 != 0 ? -1.0 : 1.0) * std::pow (q, (double) (i * i))
                   * std::cos (2.0 * (double) i * (double) c * kPi / (double) order);
        den = 1.0 + 2.0 * den;
        const double r = num / den;
        const double ww = r * r;
        const double x = std::sqrt ((1.0 - ww * k) * (1.0 - ww / k)) / (1.0 + ww);
        a.push_back ((1.0 - x) / (1.0 + x));
    }
    return a;
}

/** Two all-pass chains whose outputs differ by 90 degrees (Q lags I) from about 15 Hz to (fs/2 - 15 Hz). */
class HilbertPair
{
public:
    static constexpr int kSections = 14;

    void prepare (double sampleRate)
    {
        const auto a = hilbertCoefficients (kSections, 15.0 / sampleRate);
        for (int c = 0; c < kSections; ++c)
            coef[c] = a[(size_t) c];
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : st)
            s = {};
        qDelay = 0.0;
    }

    void process (double in, double& i, double& q) noexcept
    {
        double v0 = in, v1 = in;
        for (int c = 0; c < kSections; c += 2)
        {
            v0 = run (c, v0);
            v1 = run (c + 1, v1);
        }
        i = v0;
        q = qDelay;
        qDelay = v1;
    }

private:
    struct Section
    {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    };

    double run (int c, double x) noexcept
    {
        Section& s = st[c];
        const double y = coef[c] * (x + s.y2) - s.x2;
        s.x2 = s.x1;
        s.x1 = x;
        s.y2 = s.y1;
        s.y1 = y;
        return y;
    }

    double coef[kSections] = {};
    Section st[kSections];
    double qDelay = 0.0;
};

/** Residual (smoothed minus ideal) of a unit step that is smoothed by a cubic B-spline kernel of four samples
    (polyBLEP of order 4); `x` = distance in samples after the step, the kernel spans -2..2. */
inline double blepResidual (double x) noexcept
{
    if (x <= -2.0 || x >= 2.0)
        return 0.0;
    if (x < -1.0)
    {
        const double t = 2.0 + x;
        return t * t * t * t / 24.0;
    }
    if (x < 0.0)
        return 0.5 + x * (2.0 / 3.0 - x * x * (1.0 / 3.0 + x * (1.0 / 8.0)));
    if (x < 1.0)
        return -0.5 + x * (2.0 / 3.0 - x * x * (1.0 / 3.0 - x * (1.0 / 8.0)));
    const double t = 2.0 - x;
    return -t * t * t * t / 24.0;
}

/** Same for a unit ramp (polyBLAMP of order 4), the integral of blepResidual. */
inline double blampResidual (double x) noexcept
{
    if (x <= -2.0 || x >= 2.0)
        return 0.0;
    const double a = std::abs (x);
    if (a >= 1.0)
    {
        const double t = 2.0 - a;
        return t * t * t * t * t / 120.0;
    }
    const double a2 = a * a;
    return 7.0 / 30.0 - 0.5 * a + a2 * (1.0 / 3.0 - a2 * (1.0 / 12.0 - a * (1.0 / 40.0)));
}

/** Position of a sample relative to an event at `eventPhase`, in samples (phase difference wrapped to -0.5..0.5). */
inline double samplesFrom (double p, double eventPhase, double dt) noexcept
{
    double d = p - eventPhase;
    d -= std::floor (d + 0.5);
    return d / dt;
}

/** Carrier of the ring modulator, p = phase in cycles (0..1), dt = phase increment per sample (> 0).
    Sine; triangle and square are aligned with the sine (peak and rising zero crossing) and band-limited with
    polyBLAMP / polyBLEP of order 4. Amplitude 1. */
inline double carrierValue (int shape, double p, double dt) noexcept
{
    if (shape == 1)
    {
        double v = p < 0.25 ? 4.0 * p : p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0;
        dt = std::max (dt, 1.0e-9);
        v += -8.0 * dt * blampResidual (samplesFrom (p, 0.25, dt));
        v += 8.0 * dt * blampResidual (samplesFrom (p, 0.75, dt));
        return v;
    }
    if (shape == 2)
    {
        double v = p < 0.5 ? 1.0 : -1.0;
        dt = std::max (dt, 1.0e-9);
        v += 2.0 * blepResidual (samplesFrom (p, 0.0, dt));
        v -= 2.0 * blepResidual (samplesFrom (p, 0.5, dt));
        return v;
    }
    return std::sin (kTwoPi * p);
}

/** Feedback saturation: identity up to 0.5 (-6 dBFS), then a smooth knee with the slope 1 towards the limit 0.8. */
inline double softSaturate (double x) noexcept
{
    const double a = std::abs (x);
    if (a <= 0.5)
        return x;
    const double y = 0.5 + 0.3 * std::tanh ((a - 0.5) / 0.3);
    return x < 0.0 ? -y : y;
}
} // namespace ofx::fshift
