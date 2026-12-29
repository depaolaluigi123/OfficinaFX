// OfficinaFX - building blocks shared by the delay effects: reverse reader, bucket brigade and low-resolution
// colouration, diffusion lengths. No allocation after prepare(). GPLv3.
#pragma once

#include "Diffuser.h"
#include "FractionalDelay.h"
#include "Math.h"
#include "SvfFilter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ofx::dsp
{
/** Plays the last stretch of a delay line backwards: two grains half a stretch apart with sin^2 windows, which
    add up to one. A new length starts a second pair that takes over from the first, so it never jumps. */
class ReverseReader
{
public:
    void prepare (double sampleRate) noexcept
    {
        fadeStep = 1.0 / (0.030 * sampleRate);
        reset();
    }
    void reset() noexcept
    {
        bank = {};
        fade = -1.0;
    }
    /** `length` in samples; `mod` is added to the read position. */
    double process (const FractionalDelay& line, double length, double mod) noexcept
    {
        if (bank[0].length <= 0.0)
            bank[0] = { length, 0.0 };
        else if (fade < 0.0 && std::abs (length - bank[0].length) > 0.5)
        {
            bank[1] = { length, 0.0 };
            fade = 0.0;
        }
        double y = bank[0].read (line, mod);
        if (fade >= 0.0)
        {
            fade += fadeStep;
            y += std::min (fade, 1.0) * (bank[1].read (line, mod) - y);
            if (fade >= 1.0)
            {
                bank[0] = bank[1];
                fade = -1.0;
            }
        }
        return y;
    }

private:
    struct Bank
    {
        double length = 0.0, age = 0.0;
        double read (const FractionalDelay& line, double mod) noexcept
        {
            const double s = std::sin (kPi * age / length);
            double other = age + 0.5 * length;
            if (other >= length)
                other -= length;
            const double w = s * s;
            const double y = w * line.read (std::max (2.0, 2.0 * age + 1.0 + mod))
                             + (1.0 - w) * line.read (std::max (2.0, 2.0 * other + 1.0 + mod));
            age += 1.0;
            if (age >= length)
                age -= length;
            return y;
        }
    };
    std::array<Bank, 2> bank {};
    double fade = -1.0, fadeStep = 0.001;
};

/** Bucket brigade delay line character: the clock slows down as the delay gets longer, so longer times are
    darker, down to its lowest rate (reached at about half a second; beyond it the sound stays as it is).
    Six-pole Butterworth band limit, saturation, sample and hold at the clock rate, six-pole band limit
    again, and the noise of a compander (about 60 dB under the signal; silent input gives
    exact silence). The clock edges fall between two samples: the hold takes the value at the edge (linear
    interpolation) and weighs the sample by the time on each side, which keeps inharmonic dirt low. */
class BbdStage
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        release = std::exp (-1.0 / (0.05 * fs));
        for (auto& f : before)
            f.prepare (fs);
        for (auto& f : after)
            f.prepare (fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto& f : before)
            f.reset();
        for (auto& f : after)
            f.reset();
        phase = 1.0;
        held = previous = envelope = 0.0;
        seed = 0x2545f491u;
        lastDelay = -1.0;
    }
    /** `delaySamples` is the delay time the line is set to. */
    double process (double x, double delaySamples) noexcept
    {
        if (std::abs (delaySamples - lastDelay) > 0.005 * lastDelay)
            configure (delaySamples);
        const double y = std::tanh (1.2 * before[2].process (before[1].process (before[0].process (x)))) / 1.2;
        double out = held;
        phase += step;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            const double since = phase / step; // samples since the clock edge
            const double value = y + since * (previous - y);
            out = held + since * (value - held);
            held = value;
        }
        previous = y;
        envelope = flushTiny (std::max (std::abs (x), envelope * release));
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        const double noise = (double) (seed >> 8) * (2.0 / 16777216.0) - 1.0;
        return after[2].process (after[1].process (after[0].process (out + 0.001 * envelope * noise)));
    }

private:
    void configure (double delaySamples) noexcept
    {
        lastDelay = delaySamples;
        const double seconds = std::max (1.0, delaySamples) / fs;
        const double clock = std::clamp (8192.0 / (2.0 * seconds), 8000.0, std::min (30000.0, 0.5 * fs));
        const double width = std::min (0.33 * clock, 0.4 * fs);
        step = clock / fs;
        static constexpr double q[3] = { 0.5176, 0.7071, 1.9319 }; // the sections of a six-pole Butterworth
        for (size_t i = 0; i < 3; ++i)
        {
            before[i].set (SvfFilter::Mode::LowPass, width, q[i]);
            after[i].set (SvfFilter::Mode::LowPass, width, q[i]);
        }
    }

    std::array<SvfFilter, 3> before, after;
    double fs = 44100.0, lastDelay = -1.0, step = 0.5, phase = 1.0, held = 0.0, previous = 0.0, envelope = 0.0, release = 0.999;
    uint32_t seed = 0x2545f491u;
};

/** Early digital converter: about 11 kHz sample rate and 8 bits. */
class LoFiStage
{
public:
    void prepare (double sampleRate) noexcept
    {
        holdPeriod = std::max (2, (int) std::lround (sampleRate / 11025.0));
        reset();
    }
    void reset() noexcept
    {
        held = 0.0;
        counter = 0;
    }
    double process (double x) noexcept
    {
        if (counter == 0)
            held = std::round (std::clamp (x, -4.0, 4.0) * 127.0) / 127.0;
        counter = (counter + 1) % holdPeriod;
        return held;
    }

private:
    double held = 0.0;
    int counter = 0, holdPeriod = 4;
};

/** Lengths of a four-stage diffuser for a delay of `delaySamples` (at most 40 % of it). Left and right differ
    but add up to the same, and the sum (returned, in samples) is what the diffuser delays on average. */
inline int setDiffusionLengths (Diffuser& diffuser, double sampleRate, double delaySamples, bool right) noexcept
{
    static constexpr double ms[2][4] = { { 13.1, 19.7, 29.3, 41.9 }, { 13.9, 18.5, 30.7, 40.9 } };
    constexpr double sumMs = 104.0;
    const double scale = std::min (1.0, 0.4 * delaySamples / (sumMs * 0.001 * sampleRate));
    int total = 0;
    for (int i = 0; i < 4; ++i)
    {
        const int length = std::max (1, (int) std::lround (ms[right ? 1 : 0][i] * 0.001 * sampleRate * scale));
        diffuser.setDelay (i, length);
        total += length;
    }
    return total;
}
} // namespace ofx::dsp
