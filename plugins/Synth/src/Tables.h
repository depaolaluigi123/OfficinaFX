// OfficinaFX Synth - band limited wavetables, computed once by additive synthesis. GPLv3.
#pragma once

#include "SynthIds.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::synth
{
inline constexpr int kTableSize = 2048;
inline constexpr int kMips = 21;       ///< half an octave each: 1024 harmonics down to 1
inline constexpr int kMaxWaveFrames = 8;

/** Sine of a phase in cycles (table, linear interpolation). */
class Tables
{
public:
    static const Tables& get();

    /** Frames of a wave (0 for the waves that are not read from tables). */
    int frames (int wave) const noexcept { return count[(size_t) wave]; }
    /** kTableSize + 1 samples of one frame at one mip level. */
    const float* table (int wave, int frame, int mip) const noexcept
    {
        return data.data() + (size_t) (((first[(size_t) wave] + frame) * kMips + mip) * (kTableSize + 1));
    }
    /** Highest harmonic of a mip level. */
    int harmonics (int mip) const noexcept { return limit[mip]; }
    /** The richest level with no harmonic above half the sample rate for dt cycles per sample. */
    int mipFor (double dt) const noexcept
    {
        const double h = 0.5 / std::max (dt, 1.0e-6);
        int m = 0;
        while (m < kMips - 1 && (double) limit[m] > h)
            ++m;
        return m;
    }
    double sine (double cycles) const noexcept
    {
        const double x = (cycles - std::floor (cycles)) * kTableSize;
        const int i = (int) x;
        return sin[(size_t) i] + (x - i) * (sin[(size_t) i + 1] - sin[(size_t) i]);
    }
    static double read (const float* t, double phase) noexcept // phase 0..1
    {
        const double x = phase * kTableSize;
        const int i = (int) x & (kTableSize - 1);
        return t[i] + (x - std::floor (x)) * (t[i + 1] - t[i]);
    }

    /** Band limited step (0 -> 1) centred at 0, for t in -kBlepHalf..kBlepHalf samples. */
    static constexpr int kBlepHalf = 8, kBlepOver = 64;
    double step (double t) const noexcept
    {
        const double x = (t + kBlepHalf) * kBlepOver;
        if (x <= 0.0)
            return 0.0;
        if (x >= 2 * kBlepHalf * kBlepOver)
            return 1.0;
        const int i = (int) x;
        return blep[(size_t) i] + (x - i) * (blep[(size_t) i + 1] - blep[(size_t) i]);
    }

private:
    Tables();

    std::vector<float> data, sin, blep;
    int first[kNumWaves] = {}, count[kNumWaves] = {}, limit[kMips] = {};
};
} // namespace ofx::synth
