// OfficinaFX - building blocks shared by the reverbs: the swelling pre-filter of the "bloom" type and the
// converters of early digital hardware. No allocation after prepare(). GPLv3.
#pragma once

#include "SvfFilter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::dsp
{
/** Sparse FIR ahead of a reverb tank: 24 taps at jittered times over a window, gains rising as sin^2 towards
    its end, random signs, unit energy. The tail swells after the attack and then decays. It is linear: a new
    note neither restarts nor lowers the swell of the previous one. A new window is cross faded. */
class BloomFir
{
public:
    static constexpr int kTaps = 24;
    static double window (double decaySeconds) noexcept { return std::clamp (0.35 * decaySeconds, 0.25, 2.0); }

    /** Different seeds give unrelated patterns (left and right). */
    void prepare (double sampleRate, uint32_t seed)
    {
        fs = sampleRate;
        int size = 16;
        while (size < (int) (2.1 * fs))
            size <<= 1;
        buffer.assign ((size_t) size, 0.0);
        mask = size - 1;
        fadeStep = 1.0 / (0.05 * fs);
        double energy = 0.0;
        auto random = [&seed]
        {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            return (double) (seed >> 8) * (1.0 / 16777216.0);
        };
        for (int k = 0; k < kTaps; ++k)
        {
            position[(size_t) k] = ((double) k + 0.15 + 0.7 * random()) / (double) kTaps;
            const double s = std::sin (1.5707963267948966 * ((double) k + 1.0) / (double) kTaps);
            gain[(size_t) k] = (random() < 0.5 ? -1.0 : 1.0) * s * s;
            energy += gain[(size_t) k] * gain[(size_t) k];
        }
        for (auto& g : gain)
            g /= std::sqrt (energy);
        reset();
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0);
        writePos = 0;
        current = {};
        fade = -1.0;
    }

    /** Window in seconds (see window()). */
    void setWindow (double seconds) noexcept
    {
        if (current.window <= 0.0)
            current = tapsFor (seconds);
        else if (fade < 0.0 && std::abs (seconds - current.window) > 0.01 * current.window)
        {
            next = tapsFor (seconds);
            fade = 0.0;
        }
    }

    double process (double x) noexcept
    {
        buffer[(size_t) writePos] = x;
        double y = read (current);
        if (fade >= 0.0)
        {
            fade += fadeStep;
            y += std::min (fade, 1.0) * (read (next) - y);
            if (fade >= 1.0)
            {
                current = next;
                fade = -1.0;
            }
        }
        writePos = (writePos + 1) & mask;
        return y;
    }

private:
    struct Taps
    {
        double window = 0.0;
        std::array<int, kTaps> at {};
    };
    Taps tapsFor (double seconds) const noexcept
    {
        Taps t;
        t.window = seconds;
        for (int k = 0; k < kTaps; ++k)
            t.at[(size_t) k] = std::min (mask, (int) (position[(size_t) k] * seconds * fs));
        return t;
    }
    double read (const Taps& t) const noexcept
    {
        double y = 0.0;
        for (int k = 0; k < kTaps; ++k)
            y += gain[(size_t) k] * buffer[(size_t) ((writePos - t.at[(size_t) k]) & mask)];
        return y;
    }

    std::vector<double> buffer;
    std::array<double, kTaps> position {}, gain {};
    Taps current, next;
    double fs = 44100.0, fade = -1.0, fadeStep = 0.001;
    int writePos = 0, mask = 15;
};

/** Converters of early digital hardware: band limit at 9.5 kHz, sample and hold at 24 kHz, a 10-bit mantissa
    whose step follows the level (silence stays exactly silent), reconstruction filter. */
class VintageConverter
{
public:
    void prepare (double sampleRate) noexcept
    {
        step = std::min (1.0, 24000.0 / sampleRate);
        release = std::exp (-1.0 / (0.02 * sampleRate));
        for (auto* pair : { &before, &after })
        {
            (*pair)[0].prepare (sampleRate);
            (*pair)[1].prepare (sampleRate);
            (*pair)[0].set (SvfFilter::Mode::LowPass, 9500.0, 0.5412);
            (*pair)[1].set (SvfFilter::Mode::LowPass, 9500.0, 1.3066);
        }
        reset();
    }
    void reset() noexcept
    {
        for (auto* pair : { &before, &after })
            for (auto& f : *pair)
                f.reset();
        phase = 1.0;
        held = envelope = 0.0;
    }
    double process (double x) noexcept
    {
        x = before[1].process (before[0].process (x));
        envelope = std::max (std::abs (x), envelope * release);
        if (envelope < 1.0e-9)
            envelope = 0.0;
        phase += step;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            held = 0.0;
            if (envelope > 0.0)
            {
                int exponent = 0;
                std::frexp (envelope, &exponent);
                const double q = std::ldexp (1.0, exponent - 9);
                held = std::round (x / q) * q;
            }
        }
        return after[1].process (after[0].process (held));
    }

private:
    std::array<SvfFilter, 2> before, after;
    double step = 0.5, phase = 1.0, held = 0.0, envelope = 0.0, release = 0.999;
};
} // namespace ofx::dsp
