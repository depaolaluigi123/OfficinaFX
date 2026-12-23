// OfficinaFX - modulated delay line with cubic (Hermite) or allpass interpolation. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::dsp
{
/** Delay line whose delay (in samples, fractional) can change on every sample (chorus, flanger,
    vibrato, reverb modulation).
      Hermite  4-point cubic; exact at integer delays; the delay may be anything in [0, maxDelay]
               (reads that would need future samples are clamped, so the minimum useful delay is 1).
      Allpass  first-order allpass interpolator: flat magnitude at all frequencies, slightly
               dispersive at high frequencies; the delay must be >= 0.5. Best for fixed or slowly
               moving delays (feedback combs, reverbs). */
class FractionalDelay
{
public:
    enum class Interpolation { Hermite, Allpass };

    /** Allocates. maxDelaySamples is the largest delay that process() will be asked for. */
    void prepare (int maxDelaySamples)
    {
        maxDelay = std::max (2, maxDelaySamples);
        int size = 8;
        while (size < maxDelay + 8)
            size <<= 1;
        buffer.assign ((size_t) size, 0.0);
        mask = size - 1;
        reset();
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0);
        writePos = 0;
        apState = 0.0;
    }

    void setInterpolation (Interpolation i) noexcept { mode = i; }
    int getMaxDelay() const noexcept { return maxDelay; }

    /** Writes x, then returns the signal delayed by `delay` samples. */
    double process (double x, double delay) noexcept
    {
        write (x);
        const double y = read (delay);
        advance();
        return y;
    }

    /** Split form for several taps on one line: write(x); read(d1); read(d2); ...; advance(). */
    void write (double x) noexcept { buffer[(size_t) writePos] = x; }
    void advance() noexcept { writePos = (writePos + 1) & mask; }

    /** Integer-delay read without interpolation (k samples behind the newest; for correlation searches). */
    double tapAt (int k) const noexcept { return at (k); }

    /** Reads at `delay` samples behind the most recently written sample (call after the write). */
    double read (double delay) const noexcept
    {
        delay = std::clamp (delay, 0.0, (double) maxDelay);
        if (mode == Interpolation::Allpass)
            return readAllpass (delay);

        const int i = (int) delay;
        const double t = delay - i;
        // Hermite between p0 (i+1 behind, older) and p1 (i behind, newer), u = 1 - t after p0.
        const double pm1 = at (i + 2), p0 = at (i + 1), p1 = at (i), p2 = at (i - 1);
        const double u = 1.0 - t;
        const double c1 = 0.5 * (p1 - pm1);
        const double c2 = pm1 - 2.5 * p0 + 2.0 * p1 - 0.5 * p2;
        const double c3 = 0.5 * (p2 - pm1) + 1.5 * (p0 - p1);
        return ((c3 * u + c2) * u + c1) * u + p0;
    }

private:
    /** Sample `k` positions behind the newest one (negative k is clamped to the newest). */
    double at (int k) const noexcept
    {
        k = std::max (0, k);
        return buffer[(size_t) ((writePos - k) & mask)];
    }

    double readAllpass (double delay) const noexcept
    {
        const double d = std::max (0.5, delay);
        const int n = (int) std::floor (d - 0.5);
        const double f = d - n; // in [0.5, 1.5)
        const double a = (1.0 - f) / (1.0 + f);
        const double y = a * (at (n) - apState) + at (n + 1);
        apState = y;
        return y;
    }

    std::vector<double> buffer;
    int mask = 7, writePos = 0, maxDelay = 2;
    mutable double apState = 0.0; // allpass interpolator memory: call read()/process() once per sample
    Interpolation mode = Interpolation::Hermite;
};
} // namespace ofx::dsp
