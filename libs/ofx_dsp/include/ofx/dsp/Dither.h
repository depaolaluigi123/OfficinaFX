// OfficinaFX - word-length reduction with TPDF dither and optional noise shaping. GPLv3.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ofx::dsp
{
/** Quantises to 16/20/24 bits (or any 8..24) with triangular (TPDF, +-1 LSB) dither.
    Noise shaping (error feedback around the whole quantiser, dither included, so the total noise is shaped):
      Mild   NTF = 1 - 0.8 z^-1               (about -14 dB at low frequencies, +5 dB near Nyquist)
      Strong NTF = 1 - 1.6 z^-1 + 0.7 z^-2    (about -20 dB at low frequencies, +10 dB near Nyquist)
    The result is an exact multiple of the LSB, clipped to the representable range. */
class Dither
{
public:
    enum class Shaping { None = 0, Mild, Strong };

    void prepare (int bits, Shaping shape, int numChannels = 2, uint32_t seed = 0x9e3779b9u)
    {
        wordLength = std::clamp (bits, 8, 24);
        shaping = shape;
        channels = std::clamp (numChannels, 1, kMaxChannels);
        scale = std::ldexp (1.0, wordLength - 1);
        rng = seed != 0 ? seed : 1u;
        reset();
    }

    void reset() noexcept
    {
        for (auto& e : errors)
            e = {};
    }

    void setDitherEnabled (bool on) noexcept { ditherOn = on; }

    /** Quantises one sample of the given channel. */
    float process (float x, int channel) noexcept
    {
        auto& e = errors[(size_t) std::min (channel, channels - 1)];
        double v = (double) x * scale;
        switch (shaping)
        {
            case Shaping::Mild: v -= 0.8 * e[0]; break;
            case Shaping::Strong: v -= 1.6 * e[0] - 0.7 * e[1]; break;
            case Shaping::None:
            default: break;
        }
        const double d = ditherOn ? uniform() + uniform() : 0.0;
        const double target = v + d;
        double q = std::floor (target + 0.5);
        q = std::clamp (q, -scale, scale - 1.0);
        e[1] = e[0];
        e[0] = std::clamp (q - v, -2.0, 2.0); // keeps the feedback bounded when the output clips
        return (float) (q / scale);
    }

private:
    double uniform() noexcept // [-0.5, 0.5)
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return (double) rng / 4294967296.0 - 0.5;
    }

    static constexpr int kMaxChannels = 8;
    int wordLength = 16, channels = 2;
    double scale = 32768.0;
    Shaping shaping = Shaping::None;
    bool ditherOn = true;
    uint32_t rng = 1;
    std::array<std::array<double, 2>, kMaxChannels> errors {};
};
} // namespace ofx::dsp
