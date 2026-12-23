// OfficinaFX - small DSP/GUI building blocks shared by the compressors of this folder family
// (identical copy in each plugin, see the plugin's SPEC.md). GPLv3. Original code, public techniques.
#pragma once

#include <ofx/dsp/Ballistics.h>
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/GainComputer.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ofx::kit
{
inline double lin (double db) noexcept { return dsp::dbToGain (db); }

/** Result guard: finite and bounded to +-16 (+24 dBFS). */
inline double guard (double y) noexcept
{
    if (! (y == y))
        return 0.0;
    return std::clamp (y, -16.0, 16.0);
}

/** Deterministic white noise in [-1, 1) (xorshift32). */
struct Rng
{
    uint32_t s = 0x1234567u;
    double next() noexcept
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (double) s * (2.0 / 4294967296.0) - 1.0;
    }
};

/** Parameter smoother: one pole, jumps to the first value it sees after reset(). */
struct Smooth
{
    double v = 0.0, c = 0.0;
    bool init = false;
    void setTime (double ms, double fs) noexcept { c = dsp::timeToCoefficient (ms, fs); }
    void reset() noexcept { init = false; }
    double step (double target) noexcept
    {
        if (! init)
        {
            v = target;
            init = true;
        }
        else
            v = c * v + (1.0 - c) * target;
        return v;
    }
};

/** First-order DC blocker (about 8 Hz). */
struct DcBlock
{
    double x1 = 0.0, y1 = 0.0, r = 0.999;
    void prepare (double fs) noexcept
    {
        r = std::exp (-dsp::kTwoPi * 8.0 / fs);
        reset();
    }
    void reset() noexcept { x1 = y1 = 0.0; }
    double process (double x) noexcept
    {
        const double y = x - x1 + r * y1;
        x1 = x;
        y1 = dsp::flushTiny (y);
        return y;
    }
};

/** First-order antiderivative anti-aliased tanh (no latency, slope 1/k... see softTanh). */
struct AdaaTanh
{
    double x1 = 0.0;
    void reset() noexcept { x1 = 0.0; }
    static double lnCosh (double x) noexcept
    {
        const double a = std::abs (x);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
    }
    double process (double x) noexcept
    {
        const double d = x - x1;
        double y;
        if (std::abs (d) < 1.0e-6)
            y = std::tanh (0.5 * (x + x1));
        else
            y = (lnCosh (x) - lnCosh (x1)) / d;
        x1 = x;
        return y;
    }
};

/** Peak envelope: instant rise, exponential fall. */
struct PeakEnv
{
    double env = 0.0, c = 0.0;
    void setRelease (double ms, double fs) noexcept { c = dsp::timeToCoefficient (ms, fs); }
    void reset() noexcept { env = 0.0; }
    double process (double x) noexcept
    {
        const double a = std::abs (x);
        env = a > env ? a : dsp::flushTiny (c * env);
        return env;
    }
    double levelDb() const noexcept { return dsp::gainToDb (env); }
};

/** Running mean-square detector; levelDb() is the level of a sine of the same RMS expressed as its peak. */
struct RmsEnv
{
    double ms = 0.0, c = 0.0;
    void setTime (double timeMs, double fs) noexcept { c = dsp::timeToCoefficient (timeMs, fs); }
    void reset() noexcept { ms = 0.0; }
    double process (double x) noexcept
    {
        ms = dsp::flushTiny (c * ms + (1.0 - c) * x * x);
        return ms;
    }
    double levelDb() const noexcept { return dsp::powerToDb (2.0 * ms); }
};

/** Gain reduction in dB (>= 0) for a level in dB; ratio >= 19.99 means infinity. */
inline double grDb (double levelDb, double thresholdDb, double ratio, double kneeDb) noexcept
{
    const double r = ratio >= 19.99 ? 100.0 : std::max (1.0, ratio);
    return std::max (0.0, -dsp::compressorGainDb (levelDb, thresholdDb, r, kneeDb));
}

/** Attack/release smoothing of a gain reduction value (dB, positive): grows with `att`, shrinks with `rel`. */
inline double smoothGr (double state, double target, double attCoeff, double relCoeff) noexcept
{
    return dsp::smoothGainDb (state, target, attCoeff, relCoeff);
}

/** Program-dependent release memory: slow average of the gain reduction. After a short burst the average
    is small (fast release); after sustained reduction it is large (slow release). */
struct ProgramMemory
{
    double avg = 0.0, c = 0.0;
    void prepare (double fs, double tauMs = 500.0) noexcept
    {
        c = dsp::timeToCoefficient (tauMs, fs);
        avg = 0.0;
    }
    void reset() noexcept { avg = 0.0; }
    double update (double gr) noexcept
    {
        avg = dsp::flushTiny (c * avg + (1.0 - c) * gr);
        return avg;
    }
};

/** Peak limiter on a linked peak value (no latency): |x| * gain never exceeds the ceiling (the gain
    reaches ceiling / peak instantly and recovers smoothly). */
struct PeakLimiter
{
    double env = 0.0, g = 1.0, envC = 0.0, attC = 0.0, relC = 0.0, ceiling = 1.0;
    void prepare (double fs, double releaseMs) noexcept
    {
        envC = dsp::timeToCoefficient (releaseMs, fs);
        attC = dsp::timeToCoefficient (0.08, fs);
        relC = dsp::timeToCoefficient (4.0, fs);
        reset();
    }
    void setRelease (double ms, double fs) noexcept { envC = dsp::timeToCoefficient (ms, fs); }
    void setCeilingDb (double db) noexcept { ceiling = lin (db); }
    void reset() noexcept
    {
        env = 0.0;
        g = 1.0;
    }
    /** `peak` = max |x| over the channels of this sample; returns the gain to apply (<= 1). */
    double process (double peak) noexcept
    {
        env = peak > env ? peak : dsp::flushTiny (envC * env);
        const double target = env > ceiling ? ceiling / env : 1.0;
        const double c = target < g ? attC : relC;
        g = c * g + (1.0 - c) * target;
        if (g > target) // brickwall guard: the ceiling is never exceeded, even by an isolated new peak
            g = target;
        return g;
    }
    double reductionDb() const noexcept { return -dsp::gainToDb (g); }
};

/** Analog-style colouring: odd (soft tanh) and even (x^2, DC removed) harmonics plus optional hiss. */
struct Analog
{
    AdaaTanh tanhStage;
    DcBlock dc;
    Rng rng;
    void prepare (double fs) noexcept
    {
        dc.prepare (fs);
        tanhStage.reset();
    }
    void reset() noexcept
    {
        dc.reset();
        tanhStage.reset();
    }
    /** odd: extra drive >= 0 (0 = off); even: amplitude of the x^2 term. */
    double process (double x, double even, double odd) noexcept
    {
        x = std::clamp (x, -8.0, 8.0);
        double y = x;
        if (odd > 0.0)
        {
            const double k = 1.0 + odd;
            y = tanhStage.process (k * x) / k;
        }
        if (even > 0.0)
            y += dc.process (even * x * x);
        return y;
    }
    /** Hiss at up to -100 dBFS; `amount` 0..1, a little louder while the signal is being compressed. */
    double hiss (double amount, double grDbValue) noexcept
    {
        if (amount <= 0.0)
            return 0.0;
        return rng.next() * 1.0e-5 * amount * (0.6 + 0.4 * std::min (grDbValue, 20.0) / 20.0);
    }
};

inline double snapLog (double v, const double* table, int n) noexcept
{
    double best = table[0], bestD = 1.0e9;
    for (int i = 0; i < n; ++i)
    {
        const double d = std::abs (std::log (std::max (v, 1.0e-9) / table[i]));
        if (d < bestD)
        {
            bestD = d;
            best = table[i];
        }
    }
    return best;
}
} // namespace ofx::kit
