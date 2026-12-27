#include "Tables.h"

#include <ofx/dsp/Math.h>

#include <array>

namespace ofx::synth
{
namespace
{
    constexpr int kMaxH = 1024;
    using Spectrum = std::array<double, kMaxH + 1>; // sine amplitude of each harmonic

    std::uint32_t scramble (std::uint32_t x) noexcept
    {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return x;
    }

    Spectrum spectrum (int wave, int frame, int numFrames)
    {
        Spectrum a {};
        const double p = numFrames > 1 ? (double) frame / (numFrames - 1) : 0.0;
        switch (wave)
        {
            case wSine: // frame 1 adds a second and a third harmonic
                a[1] = 1.0;
                if (frame == 1)
                {
                    a[2] = 0.5;
                    a[3] = 0.3;
                }
                break;
            case wTriangle: // frame 1: a rounded square
                for (int k = 1; k <= kMaxH; k += 2)
                    a[(size_t) k] = frame == 0 ? ((k / 2) % 2 == 0 ? 1.0 : -1.0) / ((double) k * k) : 1.0 / k;
                break;
            case wSaw:
                for (int k = 1; k <= kMaxH; ++k)
                    a[(size_t) k] = -1.0 / k; // rising ramp
                break;
            case wOrgan: // drawbars: frame 0 the low ones, frame 1 all of them
            {
                static constexpr int number[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
                static constexpr double closed[] = { 1.0, 0.8, 0.6, 0.2, 0.1, 0.05, 0.0, 0.0, 0.0 };
                static constexpr double open[] = { 1.0, 0.9, 0.8, 0.7, 0.55, 0.5, 0.35, 0.3, 0.25 };
                for (int i = 0; i < 9; ++i)
                    a[(size_t) number[i]] = frame == 0 ? closed[i] : open[i];
                break;
            }
            case wVocal: // a, e, i, o, u: a buzz through three resonances, for a voice near 130 Hz
            {
                static constexpr double formant[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 290, 2250, 3000 },
                                                          { 570, 840, 2410 }, { 300, 870, 2240 } };
                static constexpr double level[3] = { 1.0, 0.6, 0.3 };
                for (int k = 1; k <= 160; ++k)
                {
                    const double hz = 130.0 * k;
                    double env = 0.02;
                    for (int f = 0; f < 3; ++f)
                    {
                        const double d = (hz - formant[frame][f]) / (80.0 + 30.0 * f);
                        env += level[f] / (1.0 + d * d);
                    }
                    a[(size_t) k] = env / std::sqrt ((double) k);
                }
                break;
            }
            case wTableSweep: // a saw whose resonant peak climbs
                for (int k = 1; k <= 256; ++k)
                {
                    const double d = (k - (1.0 + 23.0 * p * p)) / (1.0 + 2.0 * p);
                    a[(size_t) k] = (1.0 / k) * (0.35 + 0.65 * p) / (1.0 + std::pow (k / (2.0 + 40.0 * p), 4.0))
                                    + 0.45 * p / (1.0 + d * d);
                }
                break;
            case wTableDigital: // fixed pseudo random sets of harmonics
            {
                std::uint32_t s = 0x2545f491u + 7919u * (std::uint32_t) frame;
                a[1] = 1.0;
                for (int k = 2; k <= 64; ++k)
                {
                    s = scramble (s);
                    const double r = (s & 0xffffu) / 65536.0;
                    s = scramble (s);
                    a[(size_t) k] = r > 0.55 ? ((s & 1u) != 0 ? 1.0 : -1.0) * (r - 0.55) * 2.5 / std::pow ((double) k, 0.6) : 0.0;
                }
                break;
            }
            case wTableHollow: // odd harmonics through a comb that opens
                for (int k = 1; k <= 200; k += 2)
                    a[(size_t) k] = (0.15 + std::abs (std::cos (ofx::dsp::kPi * k * (0.02 + 0.23 * p)))) / std::pow ((double) k, 0.85);
                break;
            default: break;
        }
        return a;
    }
} // namespace

const Tables& Tables::get()
{
    static const Tables tables;
    return tables;
}

Tables::Tables()
{
    using ofx::dsp::kPi;
    using ofx::dsp::kTwoPi;

    sin.resize ((size_t) kTableSize + 1);
    for (int i = 0; i <= kTableSize; ++i)
        sin[(size_t) i] = (float) std::sin (kTwoPi * i / kTableSize);

    for (int m = 0; m < kMips; ++m)
        limit[m] = std::max (1, (int) std::floor (1024.0 * std::pow (2.0, -0.5 * m) + 1.0e-6));

    static constexpr int framesPerWave[kNumWaves] = { 2, 2, 1, 0, 2, 0, 5, 8, 8, 8, 0, 0 };
    int total = 0;
    for (int w = 0; w < kNumWaves; ++w)
    {
        first[w] = total;
        count[w] = framesPerWave[w];
        total += count[w];
    }
    data.assign ((size_t) (total * kMips * (kTableSize + 1)), 0.0f);

    std::vector<double> sum ((size_t) kTableSize);
    for (int w = 0; w < kNumWaves; ++w)
        for (int f = 0; f < count[w]; ++f)
        {
            const auto a = spectrum (w, f, count[w]);
            double energy = 0.0;
            for (int k = 1; k <= kMaxH; ++k)
                energy += 0.5 * a[(size_t) k] * a[(size_t) k];
            const double gain = w == wSaw ? 2.0 / kPi : 0.5 / std::sqrt (energy); // the saw runs from -1 to 1

            std::fill (sum.begin(), sum.end(), 0.0);
            int done = 0;
            for (int m = kMips - 1; m >= 0; --m)
            {
                for (int k = done + 1; k <= limit[m]; ++k)
                    if (a[(size_t) k] != 0.0)
                        for (int i = 0; i < kTableSize; ++i)
                            sum[(size_t) i] += a[(size_t) k] * sin[(size_t) ((k * i) & (kTableSize - 1))];
                done = std::max (done, limit[m]);
                float* t = data.data() + (size_t) (((first[w] + f) * kMips + m) * (kTableSize + 1));
                for (int i = 0; i < kTableSize; ++i)
                    t[i] = (float) (gain * sum[(size_t) i]);
                t[kTableSize] = t[0];
            }
        }

    // band limited step: the running sum of a Blackman windowed sinc
    constexpr int n = 2 * kBlepHalf * kBlepOver;
    blep.assign ((size_t) n + 2, 0.0f);
    std::vector<double> run ((size_t) n + 1);
    double acc = 0.0;
    for (int i = 0; i <= n; ++i)
    {
        const double t = (double) i / kBlepOver - kBlepHalf, x = kTwoPi * 0.45 * t;
        const double s = std::abs (x) < 1.0e-9 ? 1.0 : std::sin (x) / x;
        const double u = (double) i / n;
        acc += s * (0.42 - 0.5 * std::cos (kTwoPi * u) + 0.08 * std::cos (2.0 * kTwoPi * u));
        run[(size_t) i] = acc;
    }
    for (int i = 0; i <= n; ++i)
        blep[(size_t) i] = (float) (run[(size_t) i] / run[(size_t) n]);
    blep[(size_t) n + 1] = 1.0f;
}
} // namespace ofx::synth
