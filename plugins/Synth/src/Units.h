// OfficinaFX Synth - envelope, LFO, filter and plucked string of one voice. GPLv3.
#pragma once

#include "Tables.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace ofx::synth
{
using ofx::dsp::kPi;
using ofx::dsp::kTwoPi;

inline std::uint32_t xorshift (std::uint32_t& s) noexcept
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
/** -1..1 */
inline double randomBipolar (std::uint32_t& s) noexcept { return (double) xorshift (s) / 2147483648.0 - 1.0; }

/** Cheap tanh: exact slope at 0, flat at +-3. */
inline double softSat (double x) noexcept
{
    x = std::clamp (x, -3.0, 3.0);
    const double x2 = x * x;
    return x * (27.0 + x2) / (27.0 + 9.0 * x2);
}

// ------------------------------------------------------------------------------------------ envelope
/** Times in samples, curve as the bend of each segment: 0 straight, above 0 fast first. */
struct EnvShape
{
    double delay = 0.0, attackStep = 1.0, hold = 0.0, decayStep = 1.0, sustain = 1.0, releaseStep = 1.0;
    double bendUp = 0.0, bendDown = 0.0;

    void set (double fs, double delayMs, double attackMs, double holdMs, double decayMs, double sus, double releaseMs,
              double curve) noexcept
    {
        const auto n = [fs] (double ms) { return ms * 0.001 * fs; };
        delay = std::floor (n (delayMs));
        attackStep = 1.0 / std::max (1.0, n (std::max (0.5, attackMs)));
        hold = std::floor (n (holdMs));
        decayStep = 1.0 / std::max (1.0, n (std::max (1.0, decayMs)));
        sustain = sus;
        releaseStep = 1.0 / std::max (1.0, n (std::max (3.0, releaseMs)));
        bendUp = std::expm1 (2.0 * curve);
        bendDown = std::expm1 (4.0 * curve);
    }
};

class Envelope
{
public:
    enum class Stage { Idle, Delay, Attack, Hold, Decay, Sustain, Release };

    void reset() noexcept
    {
        stage = Stage::Idle;
        value = t = start = 0.0;
    }
    void gateOn (const EnvShape& s) noexcept
    {
        start = value;
        t = 0.0;
        stage = s.delay > 0.0 ? Stage::Delay : Stage::Attack;
    }
    void gateOff() noexcept
    {
        if (stage == Stage::Idle || stage == Stage::Release)
            return;
        if (value <= 0.0)
        {
            stage = Stage::Idle;
            return;
        }
        start = value;
        t = 0.0;
        stage = Stage::Release;
    }
    bool active() const noexcept { return stage != Stage::Idle; }
    bool released() const noexcept { return stage == Stage::Release || stage == Stage::Idle; }
    double get() const noexcept { return value; }
    Stage getStage() const noexcept { return stage; }

    double next (const EnvShape& s) noexcept
    {
        const auto bend = [] (double x, double a) { return x * (1.0 + a) / (1.0 + a * x); };
        switch (stage)
        {
            case Stage::Idle: break;
            case Stage::Delay:
                if (++t >= s.delay)
                {
                    stage = Stage::Attack;
                    t = 0.0;
                }
                break;
            case Stage::Attack:
                t += s.attackStep;
                if (t >= 1.0)
                {
                    value = 1.0;
                    stage = Stage::Hold;
                    t = 0.0;
                }
                else
                    value = start + (1.0 - start) * bend (t, s.bendUp);
                break;
            case Stage::Hold:
                if (++t > s.hold)
                {
                    stage = Stage::Decay;
                    t = 0.0;
                }
                break;
            case Stage::Decay:
                t += s.decayStep;
                if (t >= 1.0)
                {
                    value = s.sustain;
                    stage = Stage::Sustain;
                }
                else
                    value = 1.0 + (s.sustain - 1.0) * bend (t, s.bendDown);
                break;
            case Stage::Sustain: value += 0.005 * (s.sustain - value); break;
            case Stage::Release:
                t += s.releaseStep;
                if (t >= 1.0)
                {
                    value = 0.0;
                    stage = Stage::Idle;
                }
                else
                    value = start * (1.0 - bend (t, s.bendDown));
                break;
        }
        return value;
    }

private:
    Stage stage = Stage::Idle;
    double value = 0.0, t = 0.0, start = 0.0;
};

// ------------------------------------------------------------------------------------------ LFO
enum class LfoWave { Sine, Triangle, SawUp, SawDown, Square, SampleHold, Smooth };

struct LfoState
{
    double phase = 0.0, age = 0.0; ///< age in samples since the start (for the fade)
    double previous = 0.0, target = 0.0;
    std::uint32_t seed = 1;
    bool stopped = false;

    void start (std::uint32_t s) noexcept
    {
        seed = s | 1u;
        phase = age = 0.0;
        previous = 0.0;
        target = randomBipolar (seed);
        stopped = false;
    }
    void advance (double cycles, int samples, bool oneShot) noexcept
    {
        age += samples;
        if (stopped)
            return;
        phase += cycles;
        if (phase >= 1.0)
        {
            if (oneShot)
            {
                phase = 1.0;
                stopped = true;
                return;
            }
            phase -= std::floor (phase);
            previous = target;
            target = randomBipolar (seed);
        }
    }
    /** -1..1. Sine and triangle start at 0 and rise. */
    double value (LfoWave w) const noexcept
    {
        const double p = phase >= 1.0 ? 1.0 : phase;
        switch (w)
        {
            case LfoWave::Sine: return std::sin (kTwoPi * p);
            case LfoWave::Triangle: return p < 0.25 ? 4.0 * p : p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0;
            case LfoWave::SawUp: return 2.0 * p - 1.0;
            case LfoWave::SawDown: return 1.0 - 2.0 * p;
            case LfoWave::Square: return p < 0.5 ? 1.0 : -1.0;
            case LfoWave::SampleHold: return target;
            case LfoWave::Smooth: return previous + (target - previous) * (0.5 - 0.5 * std::cos (kPi * p));
        }
        return 0.0;
    }
};

// ------------------------------------------------------------------------------------------ filter
/** One stereo filter of a voice. set() at control rate, process() per channel. */
class VoiceFilter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        int size = 64;
        while (size < (int) (fs / 20.0) + 8)
            size <<= 1;
        mask = size - 1;
        for (auto& c : comb)
            c.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset() noexcept
    {
        std::memset (s, 0, sizeof (s));
        for (auto& c : comb)
            std::fill (c.begin(), c.end(), 0.0f);
        damp[0] = damp[1] = 0.0;
        write[0] = write[1] = 0;
        blockIn[0] = blockIn[1] = blockOut[0] = blockOut[1] = 0.0;
    }
    /** The right side takes over the state of the left one (a mono voice turning stereo). */
    void copyLeftToRight() noexcept
    {
        std::memcpy (s[1], s[0], sizeof (s[0]));
        std::copy (comb[0].begin(), comb[0].end(), comb[1].begin());
        damp[1] = damp[0];
        write[1] = write[0];
        blockIn[1] = blockIn[0];
        blockOut[1] = blockOut[0];
    }

    void set (int newType, double cutoff, double reso, double drive) noexcept
    {
        if (newType != type)
        {
            type = newType;
            reset();
        }
        amount = drive;
        const double hz = std::clamp (cutoff, 16.0, 0.45 * fs);
        const double q = 0.707 * std::pow (28.0, reso);
        level = 1.0 / std::sqrt (std::max (1.0, q / 1.4));
        switch (type)
        {
            case ftComb:
                length = std::clamp (fs / std::max (20.0, hz), 2.0, (double) mask - 2.0);
                feedback = 0.3 + 0.67 * reso;
                level = 1.0 - 0.6 * feedback;
                break;
            case ftFormant:
            {
                static constexpr double formant[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 290, 2250, 3000 },
                                                          { 570, 840, 2410 }, { 300, 870, 2240 } };
                const double at = 4.0 * std::clamp (std::log (cutoff / 100.0) / std::log (100.0), 0.0, 1.0);
                const int v = std::min (3, (int) at);
                const double t = at - v, fq = 4.0 + 16.0 * reso;
                for (int b = 0; b < 3; ++b)
                    coefficients (b, formant[v][b] + t * (formant[v + 1][b] - formant[v][b]), fq);
                level = 1.0;
                break;
            }
            case ftLadder:
            {
                const double g = std::tan (kPi * hz / fs);
                pole = g / (1.0 + g);
                feedback = 4.2 * reso;
                level = 1.0 + 0.4 * feedback;
                break;
            }
            default:
                coefficients (0, hz, q);
                coefficients (1, hz, 0.707);
                break;
        }
    }

    void process (int ch, float* x, int n) noexcept
    {
        if (amount > 0.0)
        {
            const double gain = 1.0 + 9.0 * amount, out = 1.0 / std::sqrt (gain);
            for (int i = 0; i < n; ++i)
                x[i] = (float) ((1.0 - amount) * x[i] + amount * 2.0 * out * softSat (gain * x[i]));
        }
        auto& z = s[ch];
        switch (type)
        {
            case ftLp12: run (ch, 0, x, n, [] (double, double, double v2, double) { return v2; }); break;
            case ftLp24:
                run (ch, 0, x, n, [] (double, double, double v2, double) { return v2; });
                run (ch, 1, x, n, [] (double, double, double v2, double) { return v2; });
                break;
            case ftHp12: run (ch, 0, x, n, [] (double v0, double v1, double v2, double k) { return v0 - k * v1 - v2; }); break;
            case ftHp24:
                run (ch, 0, x, n, [] (double v0, double v1, double v2, double k) { return v0 - k * v1 - v2; });
                run (ch, 1, x, n, [] (double v0, double v1, double v2, double k) { return v0 - k * v1 - v2; });
                break;
            case ftBandPass: run (ch, 0, x, n, [] (double, double v1, double, double k) { return k * v1; }); break;
            case ftNotch: run (ch, 0, x, n, [] (double v0, double v1, double, double k) { return v0 - k * v1; }); break;
            case ftComb:
            {
                auto* line = comb[ch].data();
                const int whole = (int) length;
                const double frac = length - whole;
                int w = write[ch];
                double low = damp[ch];
                for (int i = 0; i < n; ++i)
                {
                    const double a = line[(w - whole) & mask], b = line[(w - whole - 1) & mask];
                    low += 0.7 * (a + frac * (b - a) - low);
                    const double y = x[i] + feedback * low;
                    line[w] = (float) y;
                    w = (w + 1) & mask;
                    x[i] = (float) y;
                }
                write[ch] = w;
                damp[ch] = std::abs (low) < 1.0e-20 ? 0.0 : low;
                break;
            }
            case ftFormant:
                for (int i = 0; i < n; ++i)
                {
                    static constexpr double weight[3] = { 1.6, 1.0, 0.6 };
                    const double v0 = x[i];
                    double sum = 0.0;
                    for (int b = 0; b < 3; ++b)
                    {
                        const auto& c = co[b];
                        const double v3 = v0 - z[b][1];
                        const double v1 = c.a1 * z[b][0] + c.a2 * v3;
                        const double v2 = z[b][1] + c.a2 * z[b][0] + c.a3 * v3;
                        z[b][0] = 2.0 * v1 - z[b][0];
                        z[b][1] = 2.0 * v2 - z[b][1];
                        sum += weight[b] * c.k * v1;
                    }
                    x[i] = (float) sum;
                }
                break;
            case ftLadder:
            {
                const double g = pole, g4 = g * g * g * g;
                double s1 = z[0][0], s2 = z[0][1], s3 = z[1][0], s4 = z[1][1];
                for (int i = 0; i < n; ++i)
                {
                    const double sum = (1.0 - g) * (g * g * g * s1 + g * g * s2 + g * s3 + s4);
                    double u = softSat ((x[i] - feedback * sum) / (1.0 + feedback * g4));
                    double v = (u - s1) * g;
                    u = v + s1;
                    s1 = u + v;
                    v = (u - s2) * g;
                    u = v + s2;
                    s2 = u + v;
                    v = (u - s3) * g;
                    u = v + s3;
                    s3 = u + v;
                    v = (u - s4) * g;
                    u = v + s4;
                    s4 = u + v;
                    x[i] = (float) u;
                }
                z[0][0] = s1;
                z[0][1] = s2;
                z[1][0] = s3;
                z[1][1] = s4;
                break;
            }
            default: break;
        }
        if (level != 1.0)
            for (int i = 0; i < n; ++i)
                x[i] = (float) (x[i] * level);
        // a saturation inside a filter leaves an offset behind: a 5 Hz high pass takes it away
        if (amount > 0.0 || type == ftLadder)
        {
            const double r = 1.0 - kTwoPi * 5.0 / fs;
            double in = blockIn[ch], y = blockOut[ch];
            for (int i = 0; i < n; ++i)
            {
                y = x[i] - in + r * y;
                in = x[i];
                x[i] = (float) y;
            }
            blockIn[ch] = in;
            blockOut[ch] = std::abs (y) < 1.0e-20 ? 0.0 : y;
        }
    }

private:
    struct Coefficients
    {
        double a1 = 0.0, a2 = 0.0, a3 = 0.0, k = 1.0;
    };
    void coefficients (int i, double hz, double q) noexcept
    {
        const double g = std::tan (kPi * std::min (hz, 0.45 * fs) / fs), k = 1.0 / q;
        co[i].k = k;
        co[i].a1 = 1.0 / (1.0 + g * (g + k));
        co[i].a2 = g * co[i].a1;
        co[i].a3 = g * co[i].a2;
    }
    template <typename Out>
    void run (int ch, int stage, float* x, int n, Out&& out) noexcept
    {
        const auto c = co[stage];
        double ic1 = s[ch][stage][0], ic2 = s[ch][stage][1];
        for (int i = 0; i < n; ++i)
        {
            const double v0 = x[i], v3 = v0 - ic2;
            const double v1 = c.a1 * ic1 + c.a2 * v3;
            const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            x[i] = (float) out (v0, v1, v2, c.k);
        }
        s[ch][stage][0] = ic1;
        s[ch][stage][1] = ic2;
    }

    double fs = 44100.0, level = 1.0, amount = 0.0, pole = 0.0, feedback = 0.0, length = 100.0;
    Coefficients co[3];
    double s[2][3][2] = {};
    double damp[2] = {}, blockIn[2] = {}, blockOut[2] = {};
    std::vector<float> comb[2];
    int write[2] = {}, mask = 63, type = 0;
};

// ------------------------------------------------------------------------------------------ plucked string
/** A noise burst circulating in a delay line with a loss low pass. */
class PluckedString
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        int size = 64;
        while (size < (int) (fs / 16.0) + 16)
            size <<= 1;
        mask = size - 1;
        line.assign ((size_t) size, 0.0f);
        scratch.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset() noexcept
    {
        std::fill (line.begin(), line.end(), 0.0f);
        state = 0.0;
        write = 0;
    }
    void set (double hz, double decaySeconds, double bright) noexcept
    {
        hz = std::clamp (hz, 18.0, 0.2 * fs);
        a = 0.8 * (1.0 - bright) * (1.0 - bright) + 0.02;
        const double w = kTwoPi * hz / fs;
        const double lag = std::atan (a * std::sin (w) / (1.0 - a * std::cos (w))) / w; // of the low pass
        const double loss = (1.0 - a) / std::sqrt (1.0 - 2.0 * a * std::cos (w) + a * a);
        length = std::clamp (fs / hz - lag, 2.0, (double) mask - 4.0);
        gain = std::min (0.99995, std::pow (10.0, -3.0 / (hz * decaySeconds)) / loss);
    }
    /** After set(). position: where along the string it is plucked (0.02..0.5). */
    void pluck (double position, double bright, std::uint32_t& seed) noexcept
    {
        const int period = std::min (mask - 4, (int) std::ceil (length) + 2);
        double low = 0.0, mean = 0.0;
        const double k = 0.15 + 0.85 * bright;
        for (int i = 0; i < period; ++i)
        {
            low += k * (randomBipolar (seed) - low);
            scratch[(size_t) i] = (float) low;
        }
        const int apart = std::max (1, (int) (position * period));
        for (int i = 0; i < period; ++i)
            line[(size_t) ((write - period + i) & mask)] = scratch[(size_t) i] - scratch[(size_t) ((i + period - apart) % period)];
        for (int i = 0; i < period; ++i)
            mean += line[(size_t) ((write - period + i) & mask)];
        mean /= period;
        double energy = 0.0;
        for (int i = 0; i < period; ++i)
        {
            auto& v = line[(size_t) ((write - period + i) & mask)];
            v = (float) (v - mean);
            energy += (double) v * v;
        }
        const double norm = energy > 0.0 ? 0.6 / std::sqrt (energy / period) : 0.0;
        for (int i = 0; i < period; ++i)
            line[(size_t) ((write - period + i) & mask)] *= (float) norm;
        state = 0.0;
    }
    void process (float* out, int n) noexcept
    {
        // third order Lagrange between the samples around `length`
        const int base = (int) length - 1;
        const double d = length - base;
        const double c0 = -(d - 1.0) * (d - 2.0) * (d - 3.0) / 6.0, c1 = d * (d - 2.0) * (d - 3.0) / 2.0;
        const double c2 = -d * (d - 1.0) * (d - 3.0) / 2.0, c3 = d * (d - 1.0) * (d - 2.0) / 6.0;
        for (int i = 0; i < n; ++i)
        {
            const int at = write - base;
            const double y = c0 * line[(size_t) (at & mask)] + c1 * line[(size_t) ((at - 1) & mask)]
                             + c2 * line[(size_t) ((at - 2) & mask)] + c3 * line[(size_t) ((at - 3) & mask)];
            state = (1.0 - a) * y + a * state;
            if (std::abs (state) < 1.0e-20)
                state = 0.0;
            line[(size_t) write] = (float) (gain * state);
            write = (write + 1) & mask;
            out[i] = (float) y;
        }
    }

private:
    double fs = 44100.0, a = 0.1, gain = 0.99, length = 100.0, state = 0.0;
    int write = 0, mask = 63;
    std::vector<float> line, scratch;
};
} // namespace ofx::synth
