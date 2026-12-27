// OfficinaFX - the small classifier of the polyphonic note tracker (internal). GPLv3.
// One network is shared by all the notes: a first stage looks at the features of one note, a second one at what the
// first found for the note itself and for its harmonic neighbours (semitones, fifths, octaves...).
#pragma once

#include "PolyPitchCore.h"
#include "PolyPitchWeights.h"

#include <array>

namespace ofx::dsp::polyimpl
{
constexpr int kOffsets[] = { -24, -19, -12, -7, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 7, 12, 19, 24 };
constexpr int kNumOffsets = (int) (sizeof (kOffsets) / sizeof (kOffsets[0]));

/** y = leaky relu (or nothing) of x W + b, W stored row by input. */
template <int In, int Out, bool Activate = true>
inline void layer (const float* x, const float* w, const float* b, float* y) noexcept
{
    float acc[Out];
    for (int o = 0; o < Out; ++o)
        acc[o] = b[o];
    for (int i = 0; i < In; ++i)
    {
        const float a = x[i];
        if (a == 0.0f)
            continue;
        const float* row = w + i * Out;
        for (int o = 0; o < Out; ++o)
            acc[o] += a * row[o];
    }
    for (int o = 0; o < Out; ++o)
        y[o] = Activate && acc[o] < 0.0f ? 0.05f * acc[o] : acc[o];
}

struct Net
{
    static constexpr int kH = 12;
    std::array<float, kPitches * kH> hidden {};

    /** active[p] / struck[p]: probability that note p sounds / has just been plucked. */
    static_assert (sizeof (weights::w0) == sizeof (float) * kFeatures * weights::kA1, "weights of another feature set");
    static_assert (sizeof (weights::w3) == sizeof (float) * kNumOffsets * kH * weights::kB1, "weights of another network");

    void run (const Analyzer& analyzer, float* active, float* struck) noexcept
    {
        float in[kFeatures], a[weights::kA1], b[weights::kA2];
        std::array<bool, kPitches> heard {};
        for (int p = 0; p < kPitches; ++p)
        {
            heard[(size_t) p] = analyzer.audible (p);
            if (! heard[(size_t) p])
            {
                std::fill (hidden.begin() + p * kH, hidden.begin() + (p + 1) * kH, 0.0f);
                continue;
            }
            analyzer.features (p, in);
            layer<kFeatures, weights::kA1> (in, weights::w0, weights::b0, a);
            layer<weights::kA1, weights::kA2> (a, weights::w1, weights::b1, b);
            layer<weights::kA2, kH> (b, weights::w2, weights::b2, hidden.data() + p * kH);
        }
        float g[kNumOffsets * kH], c[weights::kB1], d[weights::kB2], out[2];
        for (int p = 0; p < kPitches; ++p)
        {
            if (! heard[(size_t) p])
            {
                active[p] = struck[p] = 0.0f;
                continue;
            }
            for (int k = 0; k < kNumOffsets; ++k)
            {
                const int q = p + kOffsets[k];
                for (int i = 0; i < kH; ++i)
                    g[k * kH + i] = q >= 0 && q < kPitches ? hidden[(size_t) (q * kH + i)] : 0.0f;
            }
            layer<kNumOffsets * kH, weights::kB1> (g, weights::w3, weights::b3, c);
            layer<weights::kB1, weights::kB2> (c, weights::w4, weights::b4, d);
            layer<weights::kB2, 2, false> (d, weights::w5, weights::b5, out);
            active[p] = 1.0f / (1.0f + std::exp (-out[0]));
            struck[p] = 1.0f / (1.0f + std::exp (-out[1]));
        }
    }
};
} // namespace ofx::dsp::polyimpl
