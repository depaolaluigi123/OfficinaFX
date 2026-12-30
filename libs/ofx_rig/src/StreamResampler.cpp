// OfficinaFX - streaming sample rate conversion. GPLv3.
#include <ofx/rig/StreamResampler.h>

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace ofx::rig
{
namespace
{
constexpr int kZeroCrossings = 16; // one side of the kernel, in samples of the lower rate
constexpr int kPhases = 256;
constexpr double kBeta = 9.0;
constexpr double kCutoff = 0.47; // cycles per sample of the lower rate

double besselI0 (double x) noexcept
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 40; ++k)
    {
        term *= (x * x) / (4.0 * k * k);
        sum += term;
    }
    return sum;
}
} // namespace

void StreamResampler::prepare (double inputRate, double outputRate, int maxPush)
{
    num = std::max<std::int64_t> (1, std::llround (inputRate));
    den = std::max<std::int64_t> (1, std::llround (outputRate));
    const auto g = std::gcd (num, den);
    num /= g;
    den /= g;
    cut = std::min (1.0, (double) den / (double) num);
    half = (int) std::ceil (kZeroCrossings / cut);

    table.assign ((size_t) (kZeroCrossings * kPhases + 2), 0.0f);
    const double i0 = besselI0 (kBeta);
    for (int i = 0; i <= kZeroCrossings * kPhases; ++i)
    {
        const double x = (double) i / kPhases;
        const double a = dsp::kTwoPi * kCutoff * x;
        const double sinc = i == 0 ? 1.0 : std::sin (a) / a;
        const double u = x / kZeroCrossings;
        const double w = besselI0 (kBeta * std::sqrt (std::max (0.0, 1.0 - u * u))) / i0;
        table[(size_t) i] = (float) (2.0 * kCutoff * sinc * w);
    }

    int size = 16;
    const int needed = 4 * half + 2 * std::max (1, maxPush) + 4 * (int) (num / den + 1) + 256;
    while (size < needed)
        size <<= 1;
    ring.assign ((size_t) size, 0.0f);
    mask = size - 1;
    reset();
}

void StreamResampler::reset() noexcept
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    received = 0;
    produced = 0;
}

void StreamResampler::push (const float* input, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
        ring[(size_t) ((received + i) & mask)] = input[i];
    received += numSamples;
}

int StreamResampler::available() const noexcept
{
    const std::int64_t last = received - 1 - half; // last whole input time that has its look-ahead
    if (last < 0)
        return 0;
    const std::int64_t count = ((last + 1) * den - 1) / num + 1;
    return (int) std::max<std::int64_t> (0, count - produced);
}

void StreamResampler::pull (float* output, int numSamples) noexcept
{
    for (int k = 0; k < numSamples; ++k, ++produced)
    {
        const std::int64_t position = produced * num;
        const std::int64_t whole = position / den;
        const double frac = (double) (position % den) / (double) den;
        double acc = 0.0;
        for (int j = -half + 1; j <= half; ++j)
        {
            const std::int64_t index = whole + j;
            const double x = std::abs ((double) j - frac) * cut * kPhases;
            if (index < 0 || x >= (double) (kZeroCrossings * kPhases))
                continue;
            const int i = (int) x;
            const double t = x - i;
            const double h = table[(size_t) i] + t * (table[(size_t) i + 1] - table[(size_t) i]);
            acc += h * ring[(size_t) (index & mask)];
        }
        output[k] = (float) (acc * cut);
    }
}

void RoundTripResampler::prepare (double hostRate, double modelRate, int maxHostBlock)
{
    maxHost = std::max (1, maxHostBlock);
    const std::int64_t host = std::max<std::int64_t> (1, std::llround (hostRate));
    const std::int64_t inner = std::max<std::int64_t> (1, std::llround (modelRate));
    resampling = host != inner;
    maxModel = resampling ? (int) ((maxHost * inner + host - 1) / host) + 2 : maxHost;
    latency = 0;
    model.assign ((size_t) maxModel, 0.0f);
    if (resampling)
    {
        down.prepare ((double) host, (double) inner, maxHost);
        up.prepare ((double) inner, (double) host, maxModel);
        // the up converter needs model samples up to (n - D) + its look-ahead, which the down converter
        // can only give once it has seen its own look-ahead in host samples
        latency = down.getLookAhead() + (int) (((up.getLookAhead() + 1) * host + inner - 1) / inner) + 1;
    }
    reset();
}

void RoundTripResampler::reset() noexcept
{
    down.reset();
    up.reset();
    pendingZeros = latency;
}

void RoundTripResampler::copyStateFrom (const RoundTripResampler& other) noexcept
{
    down = other.down; // same sizes: the vectors are reused
    up = other.up;
    pendingZeros = other.pendingZeros;
}
} // namespace ofx::rig
