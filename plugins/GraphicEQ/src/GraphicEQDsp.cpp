#include "GraphicEQDsp.h"

#include <ofx/dsp/EqKit.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <string>

namespace ofx::graphiceq
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;
}

namespace ids
{
    const char* band (int band0, int set) noexcept
    {
        static const auto table = []
        {
            std::array<std::array<std::string, kMaxBands>, kNumSets> t;
            for (int s = 0; s < kNumSets; ++s)
                for (int b = 0; b < kMaxBands; ++b)
                    t[(size_t) s][(size_t) b] = std::string (s == 0 ? "band" : "bandR") + std::to_string (b + 1);
            return t;
        }();
        return table[(size_t) std::clamp (set, 0, kNumSets - 1)][(size_t) std::clamp (band0, 0, kMaxBands - 1)].c_str();
    }

    const char* freq (int band0) noexcept
    {
        static const auto table = []
        {
            std::array<std::string, kMaxBands> t;
            for (int b = 0; b < kMaxBands; ++b)
                t[(size_t) b] = "freq" + std::to_string (b + 1);
            return t;
        }();
        return table[(size_t) std::clamp (band0, 0, kMaxBands - 1)].c_str();
    }
} // namespace ids

double effectiveGainDb (double userGainDb, double scalePercent, int rangeDb) noexcept
{
    const double lim = (double) rangeDb;
    return std::clamp (userGainDb * scalePercent * 0.01, -lim, lim);
}

double defaultFrequency (int count, int band0) noexcept
{
    // Evenly spaced on a log axis, rounded to the usual values.
    static constexpr double f4[] = { 80, 400, 2000, 10000 };
    static constexpr double f5[] = { 63, 250, 1000, 4000, 12500 };
    static constexpr double f6[] = { 63, 200, 630, 2000, 6300, 14000 };
    static constexpr double f7[] = { 50, 125, 315, 1000, 2500, 6300, 16000 };
    static constexpr double f8[] = { 40, 100, 250, 630, 1600, 4000, 8000, 16000 };
    static constexpr double f10[] = { 31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    static constexpr double f12[] = { 31.5, 56, 100, 180, 315, 560, 1000, 1800, 3150, 5600, 10000, 17000 };
    static constexpr double f15[] = { 25, 40, 63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000, 16000 };
    static constexpr double f20[] = { 22.4, 31.5, 45, 63, 90, 125, 180, 250, 355, 500,
                                      710, 1000, 1400, 2000, 2800, 4000, 5600, 8000, 11200, 16000 };
    static constexpr double f24[] = { 25, 33.5, 45, 60, 80, 106, 140, 190, 250, 335, 450, 600,
                                      800, 1060, 1400, 1900, 2500, 3350, 4500, 6000, 8000, 10600, 14000, 19000 };
    const int b = std::clamp (band0, 0, std::max (1, count) - 1);
    switch (count)
    {
        case 4: return f4[b];
        case 5: return f5[b];
        case 6: return f6[b];
        case 7: return f7[b];
        case 8: return f8[b];
        case 10: return f10[b];
        case 12: return f12[b];
        case 15: return f15[b];
        case 20: return f20[b];
        case 24: return f24[b];
        case 31: return b == 0 ? 20.0 : kCentres[b - 1];
        default: return kCentres[std::min (b, 29)];
    }
}

double resolveFrequency (float stored, int count, int band0) noexcept
{
    return stored < kFreqMin ? defaultFrequency (count, band0) : (double) stored;
}

double qScale (int count) noexcept
{
    if (count >= 30)
        return 1.0;
    const double spacing = std::log2 (defaultFrequency (count, count - 1) / defaultFrequency (count, 0)) / (count - 1);
    return std::pow (3.0 * spacing, -0.6);
}

double bandQ (int qMode, double q, double effectiveDb) noexcept
{
    if (qMode == kConstantQ)
        return q;
    // proportional: wide for small moves, narrower as the gain rises
    const double factor = std::clamp (0.4 + 0.6 * std::abs (effectiveDb) / 12.0, 0.4, 1.5);
    return q * factor;
}

Coeffs peakingCoeffs (double fs, double f0, double q, double gainDb) noexcept
{
    // Analog-matched bell (shared design): no cramping of the 16 kHz / 20 kHz pair at 44.1 kHz.
    const auto c = eqkit::design ({ eqkit::Kind::Bell, std::min (f0, 0.49 * fs), gainDb, std::max (q, 0.05) }, fs);
    return { c.b0, c.b1, c.b2, c.a1, c.a2 };
}

Coeffs butterworth2 (double fs, double f0, bool highPass) noexcept
{
    const double f = std::clamp (f0, 1.0, 0.49 * fs);
    const double w0 = 2.0 * kPi * f / fs;
    const double alpha = std::sin (w0) / (2.0 * 0.70710678118654752);
    const double cw = std::cos (w0);
    const double a0 = 1.0 + alpha;
    const double inv = 1.0 / a0;
    const double b0 = (highPass ? (1.0 + cw) : (1.0 - cw)) * 0.5 * inv;
    const double b1 = (highPass ? -(1.0 + cw) : (1.0 - cw)) * inv;
    return { b0, b1, b0, -2.0 * cw * inv, (1.0 - alpha) * inv };
}

double magnitudeDb (const Coeffs& c, double fs, double f) noexcept
{
    const double w = 2.0 * kPi * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    const auto num = c.b0 + c.b1 * z1 + c.b2 * z2;
    const auto den = 1.0 + c.a1 * z1 + c.a2 * z2;
    const double m = std::abs (num) / std::max (std::abs (den), 1.0e-30);
    return 20.0 * std::log10 (std::max (m, 1.0e-30));
}

double responseDb (const Settings& s, int set, double fs, double f, bool withFilters) noexcept
{
    double total = 0.0;
    const double q = s.q * qScale (s.bands);
    for (int b = 0; b < s.bands; ++b)
    {
        const double g = effectiveGainDb (s.gain[set][b], s.scalePercent, s.rangeDb);
        if (std::abs (g) < 0.001)
            continue;
        total += magnitudeDb (peakingCoeffs (fs, s.freq[b], bandQ (s.qMode, q, g), g), fs, f);
    }
    if (withFilters)
    {
        if (s.hpf > 0.0f)
            total += magnitudeDb (butterworth2 (fs, s.hpf, true), fs, f);
        if (s.lpf > 0.0f)
            total += magnitudeDb (butterworth2 (fs, s.lpf, false), fs, f);
    }
    return total;
}
} // namespace ofx::graphiceq
