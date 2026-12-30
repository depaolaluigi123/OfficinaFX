// OfficinaFX - chain of Schroeder allpass diffusers (reverb early field, smearing). GPLv3.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ofx::dsp
{
/** Series of 1..8 allpass filters  y = -g x + w[n-D],  w = x + g w[n-D]  with mutually
    unrelated delay lengths (4.7 ... 43 ms at size 1). The magnitude response is exactly flat, only
    the phase (and therefore the time structure) is smeared. g ~ 0.5-0.7 gives dense diffusion. */
class Diffuser
{
public:
    static constexpr int kMaxStages = 8;

    /** Allocates; maxSize is the largest scale later given to setSize(). */
    void prepare (double sampleRate, int numStagesIn = 4, double maxSize = 2.0)
    {
        fs = sampleRate;
        numStages = std::clamp (numStagesIn, 1, kMaxStages);
        maxScale = maxSize;
        for (int i = 0; i < kMaxStages; ++i)
        {
            const int cap = (int) std::ceil (kBaseMs[(size_t) i] * 0.001 * fs * maxScale) + 4;
            int size = 8;
            while (size < cap)
                size <<= 1;
            stages[(size_t) i].buffer.assign ((size_t) size, 0.0);
            stages[(size_t) i].mask = size - 1;
        }
        setSize (1.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : stages)
        {
            std::fill (s.buffer.begin(), s.buffer.end(), 0.0);
            s.pos = 0;
        }
    }

    /** Scales all delay lengths (0.1 .. maxSize). */
    void setSize (double scale) noexcept
    {
        scale = std::clamp (scale, 0.1, maxScale);
        for (int i = 0; i < kMaxStages; ++i)
            stages[(size_t) i].delay = std::max (1, (int) std::lround (kBaseMs[(size_t) i] * 0.001 * fs * scale));
    }

    /** Sets the length of one stage in samples (instead of setSize()). */
    void setDelay (int stage, int samples) noexcept
    {
        auto& s = stages[(size_t) stage];
        s.delay = std::clamp (samples, 1, s.mask);
    }

    void setGain (double g) noexcept { gain = std::clamp (g, -0.95, 0.95); }

    double process (double x) noexcept
    {
        for (int i = 0; i < numStages; ++i)
        {
            auto& s = stages[(size_t) i];
            const double delayed = s.buffer[(size_t) ((s.pos - s.delay) & s.mask)];
            const double w = x + gain * delayed;
            s.buffer[(size_t) (s.pos & s.mask)] = w;
            s.pos = (s.pos + 1) & s.mask;
            x = delayed - gain * w;
        }
        return x;
    }

private:
    struct Stage
    {
        std::vector<double> buffer;
        int mask = 7, pos = 0, delay = 1;
    };

    static constexpr std::array<double, kMaxStages> kBaseMs { 4.7, 7.9, 11.3, 16.9, 23.1, 29.5, 37.1, 43.3 };
    double fs = 44100.0, maxScale = 2.0, gain = 0.6;
    int numStages = 4;
    std::array<Stage, kMaxStages> stages;
};
} // namespace ofx::dsp
