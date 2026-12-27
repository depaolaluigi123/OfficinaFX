// OfficinaFX Synth - one oscillator of a voice, with its unison copies. GPLv3.
#pragma once

#include "Units.h"

#include <array>

namespace ofx::synth
{
struct OscSetup
{
    int wave = wSaw, unison = 1;
    double shape = 0.0;
    double dt[kMaxUnison] = {};  ///< cycles per sample of each copy
    float left[kMaxUnison] = {}, right[kMaxUnison] = {};
    const float* fm = nullptr;   ///< signal that shifts the phase
    double fmDepth = 0.0;        ///< cycles at fm = 1
    bool sync = false;
    double masterDt[kMaxUnison] = {};
    int over = 1; ///< samples rendered for each output sample (the wave is still limited for the output rate)
};

/** Brings a signal rendered kOver times too fast back to the output rate (64 taps, 60 dB). */
inline constexpr int kOver = 4;

struct Decimator
{
    static constexpr int kTaps = 64;
    float z[2 * kTaps] = {};
    int at = 0;

    void reset() noexcept
    {
        std::fill (std::begin (z), std::end (z), 0.0f);
        at = 0;
    }
    static const std::array<float, kTaps>& taps() noexcept
    {
        static const auto h = []
        {
            const auto bessel = [] (double x)
            {
                double sum = 1.0, term = 1.0;
                for (int k = 1; k < 30; ++k)
                    sum += term *= (x * x) / (4.0 * k * k);
                return sum;
            };
            std::array<float, kTaps> t {};
            double total = 0.0, raw[kTaps];
            for (int i = 0; i < kTaps; ++i)
            {
                const double m = i - 0.5 * (kTaps - 1), r = 2.0 * m / (kTaps - 1);
                const double sinc = std::sin (2.0 * 3.141592653589793 * 0.12 * m) / (3.141592653589793 * m);
                raw[i] = sinc * bessel (5.65 * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel (5.65);
                total += raw[i];
            }
            for (int i = 0; i < kTaps; ++i)
                t[(size_t) i] = (float) (raw[i] / total);
            return t;
        }();
        return h;
    }
    /** n output samples from n * kOver input samples; in and out may be the same array. */
    void process (const float* in, float* out, int n) noexcept
    {
        const float* h = taps().data();
        for (int i = 0; i < n; ++i)
        {
            for (int k = 0; k < kOver; ++k)
            {
                z[at] = z[at + kTaps] = in[i * kOver + k];
                at = (at + 1) % kTaps;
            }
            float y = 0.0f;
            for (int k = 0; k < kTaps; ++k)
                y += h[k] * z[at + k];
            out[i] = y;
        }
    }
};

struct OscState
{
    static constexpr int kRing = 32;
    double phase[kMaxUnison] = {}, mod[kMaxUnison] = {}, master[kMaxUnison] = {};
    double extra[kMaxUnison][6] = {}; ///< the other six saws of the super saw
    double band[kMaxUnison][2] = {};  ///< band pass of the pitched noise
    float ring[kMaxUnison][kRing] = {};
    int at = 0;
    std::uint32_t seed = 1;
};

namespace detail
{
    inline double wrap (double p) noexcept { return p - std::floor (p); }

    /** The sample of a table based wave at a phase. */
    struct Shape
    {
        const float* a = nullptr;
        const float* b = nullptr;
        double mix = 0.0, offset = 0.5, second = 0.0, scale = 1.0;
        int kind = 0; // 0 tables, 1 two saws, 2 pulse

        double operator() (double p) const noexcept
        {
            switch (kind)
            {
                case 1: return Tables::read (a, p) - second * Tables::read (a, wrap (p + offset));
                case 2: return scale * (Tables::read (a, wrap (p + offset)) - Tables::read (a, p));
                default:
                {
                    const double y = Tables::read (a, p);
                    return mix > 0.0 ? y + mix * (Tables::read (b, p) - y) : y;
                }
            }
        }
    };

    inline Shape shapeFor (int wave, double h, double dt) noexcept
    {
        const auto& t = Tables::get();
        const int mip = t.mipFor (dt);
        Shape s;
        if (wave == wSaw)
        {
            s.kind = 1;
            s.a = t.table (wSaw, 0, mip);
            s.second = std::min (1.0, 4.0 * h);
            s.offset = 0.1 + 0.4 * h;
        }
        else if (wave == wPulse)
        {
            s.kind = 2;
            s.a = t.table (wSaw, 0, mip);
            const double width = 0.5 - 0.47 * h;
            s.offset = 1.0 - width; // high for `width` of the cycle
            s.scale = 0.25 / std::sqrt (width * (1.0 - width));
        }
        else
        {
            const int frames = t.frames (wave);
            const double at = h * (frames - 1);
            const int f = std::min ((int) at, frames - 2);
            s.a = t.table (wave, f, mip);
            s.b = t.table (wave, f + 1, mip);
            s.mix = at - f;
        }
        return s;
    }
} // namespace detail

/** Adds n samples to left (and right, unless it is null: then everything goes left with unit pan).
    `first` receives the first copy alone, for FM, ring and nothing else. */
inline void renderOscillator (OscState& o, const OscSetup& c, float* left, float* right, float* first, int n) noexcept
{
    using detail::wrap;
    const auto& tables = Tables::get();
    int at = o.at;

    for (int u = 0; u < c.unison; ++u)
    {
        float y[64];
        const double dt = std::min (0.45, c.dt[u]);
        const double inc = dt / c.over;
        double p = o.phase[u];

        if (c.wave == wBell)
        {
            // the index is held down where the side bands would pass half the sample rate
            // the index whose first side band past half the sample rate stays 60 dB down, one step on the safe side
            static constexpr double deepest[9] = { 0.0, 0.002, 0.08, 0.34, 0.75, 1.3, 1.9, 2.6, 3.4 };
            const double room = std::clamp ((0.5 / dt - 1.0) / 3.5, 0.0, 7.999);
            const int r = (int) room;
            const double index = std::min (0.8 + 3.2 * c.shape, deepest[r] + (room - r) * (deepest[r + 1] - deepest[r])) / kTwoPi;
            for (int i = 0; i < n; ++i)
            {
                const double q = c.fm != nullptr ? p + c.fmDepth * c.fm[i] : p;
                y[i] = (float) (0.707 * tables.sine (q + index * tables.sine (o.mod[u])));
                p = wrap (p + inc);
                o.mod[u] = wrap (o.mod[u] + 3.5 * inc);
            }
        }
        else if (c.wave == wNoise)
        {
            const double f = std::clamp (inc, 1.0e-4, 0.45), q = 30.0 - 26.0 * c.shape;
            const double g = std::tan (kPi * f), k = 1.0 / q;
            const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const double gain = k * std::sqrt (0.75 * q / (kPi * f));
            double ic1 = o.band[u][0], ic2 = o.band[u][1];
            for (int i = 0; i < n; ++i)
            {
                const double v0 = randomBipolar (o.seed), v3 = v0 - ic2;
                const double v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0 * v1 - ic1;
                ic2 = 2.0 * v2 - ic2;
                y[i] = (float) (gain * v1);
            }
            o.band[u][0] = ic1;
            o.band[u][1] = ic2;
            p = wrap (p + inc * n);
        }
        else if (c.wave == wSuperSaw)
        {
            static constexpr double spread[6] = { -1.0, -0.62, -0.21, 0.19, 0.6, 0.97 };
            const float* saw = tables.table (wSaw, 0, tables.mipFor (dt * 1.03));
            const double side = 0.35 + 0.55 * c.shape, width = 0.004 + 0.022 * c.shape;
            const double norm = 0.87 / std::sqrt (1.0 + 6.0 * side * side);
            double step[6];
            for (int k = 0; k < 6; ++k)
                step[k] = inc * (1.0 + width * spread[k]);
            for (int i = 0; i < n; ++i)
            {
                const double shift = c.fm != nullptr ? c.fmDepth * c.fm[i] : 0.0;
                double sum = Tables::read (saw, wrap (p + shift));
                for (int k = 0; k < 6; ++k)
                {
                    sum += side * Tables::read (saw, wrap (o.extra[u][k] + shift));
                    o.extra[u][k] = wrap (o.extra[u][k] + step[k]);
                }
                y[i] = (float) (norm * sum);
                p = wrap (p + inc);
            }
        }
        else if (c.sync)
        {
            // Every step of the wave, its own and the restarts, is replaced by a band limited one; the output is
            // 8 samples late. Saw and pulse are drawn exactly here, the other waves are smooth tables.
            const auto shape = detail::shapeFor (c.wave, c.shape, dt);
            const bool drawn = c.wave == wSaw || c.wave == wPulse;
            const double offset = shape.offset, second = shape.second, scale = shape.scale;
            const auto value = [&] (double q) noexcept
            {
                if (c.wave == wSaw)
                    return 2.0 * q - 1.0 - second * (2.0 * wrap (q + offset) - 1.0);
                if (c.wave == wPulse)
                    return scale * 2.0 * (wrap (q + offset) - q);
                return shape (q);
            };
            const double mdt = std::min (0.45, c.masterDt[u]) / c.over;
            double m = o.master[u];
            float* ring = o.ring[u];
            int w = at;
            constexpr int half = Tables::kBlepHalf, mask = OscState::kRing - 1;
            const auto step = [&] (double jump, double since) noexcept // since: samples ago
            {
                for (int k = -half + 1; k < half; ++k)
                {
                    const double t = k + since;
                    ring[(w + half + k) & mask] += (float) (jump * (tables.step (t) - (t >= 0.0 ? 1.0 : 0.0)));
                }
            };
            // the steps passed while the phase ran from q to q + length, ending `ago` samples ago
            const auto passed = [&] (double q, double length, double ago) noexcept
            {
                if (! drawn)
                    return;
                const double first = q + length;
                if (first >= 1.0)
                    step (c.wave == wSaw ? -2.0 : 2.0 * scale, ago + (first - 1.0) / inc);
                const double shifted = wrap (q + offset) + length;
                if (shifted >= 1.0 && (c.wave == wPulse || second > 0.0))
                    step (c.wave == wSaw ? 2.0 * second : -2.0 * scale, ago + (shifted - 1.0) / inc);
            };
            for (int i = 0; i < n; ++i)
            {
                m += mdt;
                if (m >= 1.0)
                {
                    m -= 1.0;
                    const double since = m / mdt, run = (1.0 - since) * inc;
                    passed (p, run, since);
                    const double before = wrap (p + run);
                    step (value (0.0) - value (before), since);
                    passed (0.0, since * inc, 0.0);
                    p = since * inc;
                }
                else
                {
                    passed (p, inc, 0.0);
                    p = wrap (p + inc);
                }
                ring[(w + half) & mask] += (float) value (c.fm != nullptr ? wrap (p + c.fmDepth * c.fm[i]) : p);
                y[i] = ring[w & mask];
                ring[w & mask] = 0.0f;
                w = (w + 1) & mask;
            }
            o.master[u] = m;
        }
        else
        {
            const auto shape = detail::shapeFor (c.wave, c.shape, dt);
            if (c.fm != nullptr)
                for (int i = 0; i < n; ++i)
                {
                    y[i] = (float) shape (wrap (p + c.fmDepth * c.fm[i]));
                    p = wrap (p + inc);
                }
            else
                for (int i = 0; i < n; ++i)
                {
                    y[i] = (float) shape (p);
                    p += inc;
                    if (p >= 1.0)
                        p -= 1.0;
                }
        }
        o.phase[u] = p;

        if (u == 0 && first != nullptr)
            std::memcpy (first, y, sizeof (float) * (size_t) n);
        if (right == nullptr)
            for (int i = 0; i < n; ++i)
                left[i] += y[i];
        else
            for (int i = 0; i < n; ++i)
            {
                left[i] += c.left[u] * y[i];
                right[i] += c.right[u] * y[i];
            }
    }
    o.at = (at + n) & (OscState::kRing - 1);
}
} // namespace ofx::synth
