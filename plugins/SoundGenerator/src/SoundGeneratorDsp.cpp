#include "SoundGeneratorDsp.h"

#include <ofx/dsp/Fft.h>

#include <complex>
#include <memory>

namespace ofx::soundgenerator
{
// ---------------------------------------------------------------------------------------------- wave tables
double WaveTables::harmonicAmplitude (Wave w, int h) noexcept
{
    const double pi = dsp::kPi;
    switch (w)
    {
        case Wave::Saw: return (2.0 / pi) * ((h & 1) ? 1.0 : -1.0) / (double) h;
        case Wave::Square: return (h & 1) ? (4.0 / pi) / (double) h : 0.0;
        case Wave::Triangle:
            return (h & 1) ? (8.0 / (pi * pi)) * (((h - 1) / 2) & 1 ? -1.0 : 1.0) / ((double) h * (double) h) : 0.0;
    }
    return 0.0;
}

void WaveTables::build (double sampleRate)
{
    limitHz = std::min (kHighestHz, 0.49 * sampleRate);
    tableCount = (int) std::ceil ((double) kPerOctave * std::log2 (kHighestHz / kLowestHz)) + 1;
    harmonicCount.assign ((size_t) tableCount, 1);
    tableSize.assign ((size_t) tableCount, 2048);
    for (auto& t : tables)
        t.assign ((size_t) tableCount, {});

    std::vector<std::unique_ptr<dsp::Fft>> ffts (24);
    std::vector<dsp::Cpx> buf;

    for (int i = 0; i < tableCount; ++i)
    {
        const int h = std::max (1, (int) std::floor (limitHz / topFrequency (i) + 1.0e-9));
        int n = 2048;
        while (n < 8 * h)
            n <<= 1;
        harmonicCount[(size_t) i] = h;
        tableSize[(size_t) i] = n;

        int order = 0;
        while ((1 << order) < n)
            ++order;
        if (ffts[(size_t) order] == nullptr)
            ffts[(size_t) order] = std::make_unique<dsp::Fft> (order);
        const auto& fft = *ffts[(size_t) order];

        for (int w = 0; w < 3; ++w)
        {
            buf.assign ((size_t) n, dsp::Cpx {});
            for (int k = 1; k <= h; ++k)
            {
                const double b = harmonicAmplitude ((Wave) w, k);
                if (b == 0.0)
                    continue;
                // x[n] = sum b sin (2 pi k n / N): X[k] = -j N b / 2, X[N - k] = +j N b / 2
                buf[(size_t) k] = { 0.0, -0.5 * (double) n * b };
                buf[(size_t) (n - k)] = { 0.0, 0.5 * (double) n * b };
            }
            fft.inverse (buf.data());
            auto& t = tables[w][(size_t) i];
            t.resize ((size_t) n);
            for (int j = 0; j < n; ++j)
                t[(size_t) j] = (float) buf[(size_t) j].re;
        }
    }
}

// ---------------------------------------------------------------------------------------------- pink filter
namespace
{
    /** Solves the symmetric positive definite system M x = b (n x n, row major) by Cholesky; returns false if it fails. */
    bool choleskyFactor (std::vector<double>& m, int n)
    {
        for (int j = 0; j < n; ++j)
        {
            double d = m[(size_t) (j * n + j)];
            for (int k = 0; k < j; ++k)
                d -= m[(size_t) (j * n + k)] * m[(size_t) (j * n + k)];
            if (! (d > 0.0))
                return false;
            const double l = std::sqrt (d);
            m[(size_t) (j * n + j)] = l;
            for (int i = j + 1; i < n; ++i)
            {
                double s = m[(size_t) (i * n + j)];
                for (int k = 0; k < j; ++k)
                    s -= m[(size_t) (i * n + k)] * m[(size_t) (j * n + k)];
                m[(size_t) (i * n + j)] = s / l;
            }
        }
        return true;
    }

    void choleskySolve (const std::vector<double>& l, int n, std::vector<double>& b)
    {
        for (int i = 0; i < n; ++i)
        {
            double s = b[(size_t) i];
            for (int k = 0; k < i; ++k)
                s -= l[(size_t) (i * n + k)] * b[(size_t) k];
            b[(size_t) i] = s / l[(size_t) (i * n + i)];
        }
        for (int i = n - 1; i >= 0; --i)
        {
            double s = b[(size_t) i];
            for (int k = i + 1; k < n; ++k)
                s -= l[(size_t) (k * n + i)] * b[(size_t) k];
            b[(size_t) i] = s / l[(size_t) (i * n + i)];
        }
    }
} // namespace

void PinkFilter::design (double sampleRate)
{
    fs = sampleRate;
    constexpr double f0 = 10.0, perOctave = 2.0, topFraction = 0.40;
    constexpr int gridSize = 400;
    constexpr double ridge = 1.0e-10;

    int n = (int) std::floor (std::log2 (topFraction * fs / f0) * perOctave) + 1;
    n = std::clamp (n, 2, kMaxPoles);
    for (int k = 0; k < kMaxPoles; ++k)
    {
        a[k] = g[k] = s[k] = 0.0;
        if (k < n)
            a[k] = std::exp (-dsp::kTwoPi * f0 * std::pow (2.0, (double) k / perOctave) / fs);
    }
    count = n;

    // Target |H| = 1 / sqrt (f). H is a sum of one-pole responses, so for a fixed phase the gains are a linear least
    // squares problem; the phase is taken from the previous solution and the fit is repeated.
    const double fLow = 15.0, fHigh = 0.45 * fs;
    std::vector<dsp::Cpx> b ((size_t) (gridSize * n));
    std::vector<double> rows ((size_t) (2 * gridSize * n));
    for (int m = 0; m < gridSize; ++m)
    {
        const double f = fLow * std::pow (fHigh / fLow, (double) m / (gridSize - 1));
        const double w = dsp::kTwoPi * f / fs;
        const double tgtInv = std::sqrt (f); // 1 / target
        for (int k = 0; k < n; ++k)
        {
            const std::complex<double> z = (1.0 - a[k]) / (1.0 - a[k] * std::exp (std::complex<double> (0.0, -w)));
            b[(size_t) (m * n + k)] = { z.real(), z.imag() };
            rows[(size_t) (m * n + k)] = z.real() * tgtInv;
            rows[(size_t) ((gridSize + m) * n + k)] = z.imag() * tgtInv;
        }
    }
    std::vector<double> normal ((size_t) (n * n), 0.0);
    double trace = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j <= i; ++j)
        {
            double sum = 0.0;
            for (int r = 0; r < 2 * gridSize; ++r)
                sum += rows[(size_t) (r * n + i)] * rows[(size_t) (r * n + j)];
            normal[(size_t) (i * n + j)] = normal[(size_t) (j * n + i)] = sum;
        }
    for (int i = 0; i < n; ++i)
        trace += normal[(size_t) (i * n + i)];
    for (int i = 0; i < n; ++i)
        normal[(size_t) (i * n + i)] += ridge * trace / (double) n;
    const bool ok = choleskyFactor (normal, n);

    std::vector<double> gains ((size_t) n, 1.0), rhs ((size_t) n);
    std::vector<double> tgt ((size_t) (2 * gridSize));
    for (int iter = 0; ok && iter < 40; ++iter)
    {
        for (int m = 0; m < gridSize; ++m)
        {
            double re = 0.0, im = 0.0;
            for (int k = 0; k < n; ++k)
            {
                re += b[(size_t) (m * n + k)].re * gains[(size_t) k];
                im += b[(size_t) (m * n + k)].im * gains[(size_t) k];
            }
            const double mag = std::max (1.0e-30, std::hypot (re, im));
            tgt[(size_t) m] = re / mag;
            tgt[(size_t) (gridSize + m)] = im / mag;
        }
        for (int i = 0; i < n; ++i)
        {
            double sum = 0.0;
            for (int r = 0; r < 2 * gridSize; ++r)
                sum += rows[(size_t) (r * n + i)] * tgt[(size_t) r];
            rhs[(size_t) i] = sum;
        }
        choleskySolve (normal, n, rhs);
        gains = rhs;
    }

    // unit variance output for a unit variance white input: sum g_j g_k c_j c_k / (1 - a_j a_k), c = 1 - a
    double variance = 0.0;
    for (int j = 0; j < n; ++j)
        for (int k = 0; k < n; ++k)
            variance += gains[(size_t) j] * gains[(size_t) k] * (1.0 - a[j]) * (1.0 - a[k]) / (1.0 - a[j] * a[k]);
    const double scale = variance > 0.0 ? 1.0 / std::sqrt (variance) : 1.0;
    for (int k = 0; k < n; ++k)
        g[k] = ok ? gains[(size_t) k] * scale : 0.0;
}

bool PinkFilter::isFinite() const noexcept
{
    for (int k = 0; k < count; ++k)
        if (! std::isfinite (s[k]))
            return false;
    return true;
}

double PinkFilter::magnitude (double hz) const noexcept
{
    const double w = dsp::kTwoPi * hz / fs;
    std::complex<double> h (0.0, 0.0);
    for (int k = 0; k < count; ++k)
        h += g[k] * (1.0 - a[k]) / (1.0 - a[k] * std::exp (std::complex<double> (0.0, -w)));
    return std::abs (h);
}
} // namespace ofx::soundgenerator
