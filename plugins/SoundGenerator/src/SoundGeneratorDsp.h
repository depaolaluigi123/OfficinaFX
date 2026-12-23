// DSP building blocks of Officina Sound Generator: ramps, noise sources, band-limited wavetables, pink filter.
#pragma once

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::soundgenerator
{
// ---------------------------------------------------------------------------------------------- ramps
/** Linear ramp to a target in a given number of samples. next() once per sample. */
struct LinRamp
{
    double cur = 0.0, tgt = 0.0, step = 0.0;
    int left = 0;

    void setCurrent (double v) noexcept
    {
        cur = tgt = v;
        step = 0.0;
        left = 0;
    }
    void setTarget (double v, int samples) noexcept
    {
        if (v == tgt)
            return;
        tgt = v;
        left = std::max (1, samples);
        step = (tgt - cur) / (double) left;
    }
    double next() noexcept
    {
        if (left > 0)
        {
            cur += step;
            if (--left == 0)
                cur = tgt;
        }
        return cur;
    }
    bool active() const noexcept { return left > 0; }
};

/** Geometric ramp (constant ratio per sample), for frequencies. The value stays positive. */
struct GeoRamp
{
    double cur = 1.0, tgt = 1.0, ratio = 1.0;
    int left = 0;

    void setCurrent (double v) noexcept
    {
        cur = tgt = v;
        ratio = 1.0;
        left = 0;
    }
    void setTarget (double v, int samples) noexcept
    {
        if (v == tgt)
            return;
        tgt = v;
        left = std::max (1, samples);
        ratio = std::pow (tgt / cur, 1.0 / (double) left);
    }
    double next() noexcept
    {
        if (left > 0)
        {
            cur *= ratio;
            if (--left == 0)
                cur = tgt;
        }
        return cur;
    }
    bool active() const noexcept { return left > 0; }
};

// ---------------------------------------------------------------------------------------------- noise
/** PCG32 generator (public domain algorithm). */
class Pcg32
{
public:
    void seed (std::uint64_t s) noexcept
    {
        state = 0u;
        next();
        state += s * 0x9E3779B97F4A7C15ull + 0x1234567ull;
        next();
    }
    std::uint32_t next() noexcept
    {
        const std::uint64_t old = state;
        state = old * 6364136223846793005ull + 1442695040888963407ull;
        const std::uint32_t xorshifted = (std::uint32_t) (((old >> 18u) ^ old) >> 27u);
        const std::uint32_t rot = (std::uint32_t) (old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
    }
    /** Uniform in (0, 1), never 0 or 1. */
    double uniform() noexcept { return ((double) next() + 0.5) * (1.0 / 4294967296.0); }

private:
    std::uint64_t state = 0u;
};

/** Unit-variance Gaussian noise (Box-Muller). */
class GaussianNoise
{
public:
    void seed (std::uint64_t s) noexcept
    {
        rng.seed (s);
        hasSpare = false;
    }
    double next() noexcept
    {
        if (hasSpare)
        {
            hasSpare = false;
            return spare;
        }
        const double r = std::sqrt (-2.0 * std::log (rng.uniform()));
        const double a = dsp::kTwoPi * rng.uniform();
        spare = r * std::sin (a);
        hasSpare = true;
        return r * std::cos (a);
    }

private:
    Pcg32 rng;
    double spare = 0.0;
    bool hasSpare = false;
};

/** Pink noise (-3.01 dB/octave) from white noise: a sum of one-pole low-pass filters, two per octave from 10 Hz up to
    0.4 fs. The gains are fitted at prepare time (design()), for any sample rate, so that the magnitude follows 1/sqrt(f)
    from 20 Hz to 0.45 fs, and normalised so that a unit-variance white input gives a unit-variance output. */
class PinkFilter
{
public:
    static constexpr int kMaxPoles = 48;

    void design (double sampleRate);
    void reset() noexcept
    {
        for (int k = 0; k < count; ++k)
            s[k] = 0.0;
    }
    double process (double x) noexcept
    {
        double y = 0.0;
        for (int k = 0; k < count; ++k)
        {
            s[k] = a[k] * s[k] + (1.0 - a[k]) * x;
            y += g[k] * s[k];
        }
        return y;
    }
    bool isFinite() const noexcept;

    /** Magnitude (linear, relative to the unit-variance normalisation) at a frequency. */
    double magnitude (double hz) const noexcept;
    int numPoles() const noexcept { return count; }

private:
    int count = 0;
    double fs = 44100.0;
    double a[kMaxPoles] = {}, g[kMaxPoles] = {}, s[kMaxPoles] = {};
};

/** Brown noise: white through a one-pole low-pass at 6 Hz (-6 dB/octave above it), unit-variance output. */
class BrownFilter
{
public:
    static constexpr double kCornerHz = 6.0;
    void design (double sampleRate) noexcept
    {
        a = std::exp (-dsp::kTwoPi * kCornerHz / sampleRate);
        norm = 1.0 / std::sqrt ((1.0 - a) / (1.0 + a));
        y = 0.0;
    }
    void reset() noexcept { y = 0.0; }
    double process (double x) noexcept
    {
        y = a * y + (1.0 - a) * x;
        return y * norm;
    }
    bool isFinite() const noexcept { return std::isfinite (y); }
    double magnitude (double hz, double fs) const noexcept
    {
        const double w = dsp::kTwoPi * hz / fs;
        const double re = 1.0 - a * std::cos (w), im = a * std::sin (w);
        return (1.0 - a) * norm / std::sqrt (re * re + im * im);
    }

private:
    double a = 0.0, norm = 1.0, y = 0.0;
};

// ---------------------------------------------------------------------------------------------- wavetables
enum class Wave
{
    Square = 0,
    Triangle,
    Saw
};

/** Band-limited square, triangle and saw tables, one per third of an octave from 10 Hz.
    Table i serves the fundamentals up to its top frequency 10 * 2^((i + 1) / 3) Hz and holds the harmonics of the ideal
    wave that stay below min (20 kHz, 0.49 fs) at that top frequency. The size is the next power of two of 8 times the
    harmonics (at least 2048). Built with an inverse FFT; the amplitudes are those of the ideal waves (peak 1, the Gibbs
    overshoot of the truncated series is kept: about +0.75 dB saw, +1.4 dB square, none for the triangle). */
class WaveTables
{
public:
    static constexpr double kLowestHz = 10.0;
    static constexpr int kPerOctave = 3;
    static constexpr double kHighestHz = 20000.0;

    void build (double sampleRate);

    int numTables() const noexcept { return tableCount; }
    double harmonicLimitHz() const noexcept { return limitHz; }
    int harmonics (int i) const noexcept { return harmonicCount[(size_t) i]; }
    int size (int i) const noexcept { return tableSize[(size_t) i]; }
    double topFrequency (int i) const noexcept { return kLowestHz * std::pow (2.0, (double) (i + 1) / kPerOctave); }
    const float* table (Wave w, int i) const noexcept { return tables[(int) w][(size_t) i].data(); }

    /** Position in table units: floor () is the table index that serves `hz`. */
    static double position (double hz) noexcept
    {
        return (double) kPerOctave * std::log2 (std::max (hz, kLowestHz) / kLowestHz);
    }
    int clampIndex (int i) const noexcept { return std::clamp (i, 0, tableCount - 1); }

    /** Amplitude of harmonic h of the ideal wave (0 for the missing even harmonics). */
    static double harmonicAmplitude (Wave w, int h) noexcept;

    /** Hermite (4 point) interpolation; phase in [0, 1). */
    double read (Wave w, int i, double phase) const noexcept
    {
        const float* t = tables[(int) w][(size_t) i].data();
        const int n = tableSize[(size_t) i], mask = n - 1;
        const double pos = phase * (double) n;
        const int i1 = (int) pos;
        const double fr = pos - (double) i1;
        const int k = i1 & mask;
        const double y0 = t[(k - 1) & mask], y1 = t[k], y2 = t[(k + 1) & mask], y3 = t[(k + 2) & mask];
        const double c1 = 0.5 * (y2 - y0);
        const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
        const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * fr + c2) * fr + c1) * fr + y1;
    }

private:
    int tableCount = 0;
    double limitHz = 20000.0;
    std::vector<int> harmonicCount, tableSize;
    std::vector<std::vector<float>> tables[3];
};

/** One wavetable oscillator: phase accumulator in double, table chosen from the frequency, cross-fade of 5 ms between
    adjacent tables when the frequency glides across a table boundary. Going up switches at the boundary (the next table has
    fewer harmonics, so it is always safe); going down waits until the frequency is 0.15 table steps below. */
class WaveOsc
{
public:
    void prepare (const WaveTables* t, double sampleRate) noexcept
    {
        tables = t;
        fs = sampleRate;
        fadeStep = 1.0 / std::max (1.0, 0.005 * sampleRate);
    }
    void reset (double hz) noexcept
    {
        phase = 0.0;
        cur = old = tables->clampIndex ((int) std::floor (WaveTables::position (limit (hz))));
        mix = 1.0;
        lastHz = -1.0;
    }
    /** Next sample of the ideal wave (peak about 1) and advance by `hz`. */
    double next (Wave w, double hz) noexcept
    {
        hz = limit (hz);
        if (hz != lastHz)
        {
            lastHz = hz;
            inc = hz / fs;
            const double pos = WaveTables::position (hz);
            const int want = tables->clampIndex ((int) std::floor (pos));
            if (want > cur || (want < cur && pos < (double) cur - 0.15))
            {
                old = cur;
                cur = want;
                mix = 0.0;
            }
        }
        double v = tables->read (w, cur, phase);
        if (mix < 1.0)
        {
            mix = std::min (1.0, mix + fadeStep);
            v = mix * v + (1.0 - mix) * tables->read (w, old, phase);
        }
        phase += inc;
        phase -= std::floor (phase);
        return v;
    }

private:
    double limit (double hz) const noexcept { return std::min (hz, 0.49 * fs); }

    const WaveTables* tables = nullptr;
    double fs = 44100.0, phase = 0.0, inc = 0.0, lastHz = -1.0, mix = 1.0, fadeStep = 0.01;
    int cur = 0, old = 0;
};
} // namespace ofx::soundgenerator
