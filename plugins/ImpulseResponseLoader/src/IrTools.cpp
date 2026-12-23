#include "IrTools.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ofx::impulseresponseloader
{
using namespace ofx::dsp;

namespace
{
    struct Rng
    {
        explicit Rng (uint32_t seed) : s (seed ? seed : 1u) {}
        uint32_t next() noexcept
        {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            return s;
        }
        double uniform() noexcept { return (double) (next() >> 8) * (1.0 / 16777216.0); }
        double gauss() noexcept { return uniform() + uniform() + uniform() + uniform() - 2.0; }
        uint32_t s;
    };

    void filterInPlace (std::vector<double>& x, BiquadType t, double fs, double f, double q, double gainDb = 0.0)
    {
        Biquad b;
        b.setCoeffs (makeBiquadCoeffs (t, fs, std::min (f, fs * 0.45), q, gainDb));
        for (auto& v : x)
            v = b.process (v);
    }

    double energy (const std::vector<double>& x)
    {
        double e = 0.0;
        for (double v : x)
            e += v * v;
        return e;
    }

    struct ReverbSpec
    {
        double length;            // seconds
        double rtLow, rtMid, rtHigh;
        double lowHz, highHz;     // band split
        double rise;              // seconds, onset of the late field
        double lateStart;         // seconds
        int earlyCount;
        double earlyFirst, earlyLast, earlyTau; // seconds
        double earlyLevel;
    };

    std::vector<double> reverbChannel (const ReverbSpec& s, double fs, uint32_t seed)
    {
        const int n = (int) std::lround (s.length * fs);
        Rng rng (seed);
        std::vector<double> white ((size_t) n), lo, mid, hi;
        for (auto& v : white)
            v = rng.gauss();
        lo = mid = hi = white;
        filterInPlace (lo, BiquadType::LowPass, fs, s.lowHz, 0.7071);
        filterInPlace (lo, BiquadType::LowPass, fs, s.lowHz, 0.7071);
        filterInPlace (hi, BiquadType::HighPass, fs, s.highHz, 0.7071);
        filterInPlace (hi, BiquadType::HighPass, fs, s.highHz, 0.7071);
        filterInPlace (mid, BiquadType::HighPass, fs, s.lowHz, 0.7071);
        filterInPlace (mid, BiquadType::LowPass, fs, s.highHz, 0.7071);
        std::vector<double> h ((size_t) n, 0.0);
        const int start = (int) std::lround (s.lateStart * fs);
        for (int i = start; i < n; ++i)
        {
            const double t = (double) (i - start) / fs;
            const double env = 1.0 - std::exp (-t / std::max (1.0e-4, s.rise));
            h[(size_t) i] = env * (lo[(size_t) i] * std::exp (-6.9078 * t / s.rtLow) + mid[(size_t) i] * std::exp (-6.9078 * t / s.rtMid)
                                   + hi[(size_t) i] * std::exp (-6.9078 * t / s.rtHigh));
        }
        // scale the late field to unit energy, then add the early reflections on top
        const double e = energy (h);
        if (e > 0.0)
            for (auto& v : h)
                v /= std::sqrt (e);
        Rng er (seed * 7u + 3u);
        for (int k = 0; k < s.earlyCount; ++k)
        {
            const double u = s.earlyCount > 1 ? (double) k / (double) (s.earlyCount - 1) : 0.0;
            const double t = s.earlyFirst + (s.earlyLast - s.earlyFirst) * std::pow (u, 0.65) + 0.0004 * (er.uniform() - 0.5);
            const int idx = (int) std::lround (t * fs);
            if (idx >= n)
                continue;
            const double g = s.earlyLevel * std::exp (-(t - s.earlyFirst) / s.earlyTau) * (0.7 + 0.3 * er.uniform())
                             * (er.uniform() < 0.25 ? -1.0 : 1.0);
            h[(size_t) idx] += g;
            if (idx + 1 < n)
                h[(size_t) idx + 1] += 0.5 * g; // a little low-pass smear
        }
        // final fade over the last 5 %
        const int fade = n / 20;
        for (int i = 0; i < fade; ++i)
            h[(size_t) (n - 1 - i)] *= 0.5 - 0.5 * std::cos (kPi * (double) i / (double) fade);
        return h;
    }

    struct CabSpec
    {
        double hp, res, resDb, resQ, pres, presDb, presQ, dip, dipDb, lp;
        double tail, tailTau;
        double refl[3];
    };

    std::vector<double> cabinet (const CabSpec& c, double fs)
    {
        const int n = (int) std::lround (0.06 * fs);
        std::vector<double> h ((size_t) n, 0.0);
        h[0] = 1.0;
        const double gains[3] = { 0.35, -0.25, 0.18 };
        for (int k = 0; k < 3; ++k)
        {
            const int idx = (int) std::lround (c.refl[k] * 0.001 * fs);
            if (idx > 0 && idx < n)
                h[(size_t) idx] += gains[k];
        }
        Rng rng (991u + (uint32_t) c.hp);
        std::vector<double> noise ((size_t) n);
        for (auto& v : noise)
            v = rng.gauss();
        filterInPlace (noise, BiquadType::HighPass, fs, 250.0, 0.7071);
        filterInPlace (noise, BiquadType::LowPass, fs, 2800.0, 0.7071);
        for (int i = 0; i < n; ++i)
            h[(size_t) i] += c.tail * noise[(size_t) i] * std::exp (-(double) i / fs / c.tailTau);
        filterInPlace (h, BiquadType::HighPass, fs, c.hp, 0.75);
        filterInPlace (h, BiquadType::Peak, fs, c.res, c.resQ, c.resDb);
        filterInPlace (h, BiquadType::Peak, fs, c.pres, c.presQ, c.presDb);
        filterInPlace (h, BiquadType::Peak, fs, c.dip, 1.2, c.dipDb);
        filterInPlace (h, BiquadType::LowPass, fs, c.lp, 0.6);
        filterInPlace (h, BiquadType::LowPass, fs, c.lp * 1.15, 0.7071);
        const int fade = n / 5;
        for (int i = 0; i < fade; ++i)
            h[(size_t) (n - 1 - i)] *= 0.5 - 0.5 * std::cos (kPi * (double) i / (double) fade);
        return h;
    }

    std::vector<float> toFloat (std::vector<double> h)
    {
        const double e = energy (h);
        const double g = e > 0.0 ? 1.0 / std::sqrt (e) : 1.0;
        std::vector<float> o (h.size());
        for (size_t i = 0; i < h.size(); ++i)
            o[i] = (float) (h[i] * g);
        return o;
    }
} // namespace

SourceIr generateIr (int source, double fs)
{
    SourceIr ir;
    ir.sampleRate = fs;
    switch (source)
    {
        case kSourceSmallRoom:
        {
            const ReverbSpec s { 0.9, 0.55, 0.45, 0.28, 250.0, 3500.0, 0.004, 0.006, 14, 0.0025, 0.030, 0.018, 0.5 };
            ir.channels = { toFloat (reverbChannel (s, fs, 101u)), toFloat (reverbChannel (s, fs, 202u)) };
            break;
        }
        case kSourceLargeHall:
        {
            const ReverbSpec s { 4.8, 3.6, 2.8, 1.5, 250.0, 3500.0, 0.030, 0.035, 22, 0.020, 0.120, 0.060, 0.35 };
            ir.channels = { toFloat (reverbChannel (s, fs, 303u)), toFloat (reverbChannel (s, fs, 404u)) };
            break;
        }
        case kSourcePlate:
        {
            const ReverbSpec s { 2.8, 1.4, 1.9, 2.2, 400.0, 4500.0, 0.0015, 0.0, 0, 0.0, 0.0, 1.0, 0.0 };
            ir.channels = { toFloat (reverbChannel (s, fs, 505u)), toFloat (reverbChannel (s, fs, 606u)) };
            break;
        }
        case kSourceCab1x12:
        {
            const CabSpec c { 85.0, 120.0, 5.0, 3.0, 3200.0, 4.5, 1.4, 1200.0, -2.5, 5200.0, 0.05, 0.012, { 0.35, 0.8, 1.3 } };
            ir.channels = { toFloat (cabinet (c, fs)) };
            break;
        }
        case kSourceCab4x12:
        {
            const CabSpec c { 70.0, 90.0, 6.0, 3.0, 2600.0, 3.5, 1.2, 900.0, -3.0, 4600.0, 0.07, 0.018, { 0.55, 1.2, 1.9 } };
            ir.channels = { toFloat (cabinet (c, fs)) };
            break;
        }
        case kSourceCab2x10:
        {
            const CabSpec c { 110.0, 150.0, 4.0, 3.0, 3800.0, 5.0, 1.6, 1500.0, -2.0, 6200.0, 0.04, 0.010, { 0.3, 0.7, 1.1 } };
            ir.channels = { toFloat (cabinet (c, fs)) };
            break;
        }
        default: break;
    }
    return ir;
}

std::vector<double> resample (const std::vector<double>& in, double ratio)
{
    if (in.empty() || ratio <= 0.0)
        return {};
    const double cut = std::min (1.0, 1.0 / ratio); // anti-alias when shrinking the sample count
    const double zeros = 12.0;
    const int res = 256;
    // table of sinc(u) * Blackman-Harris(u / zeros) for u in [0, zeros]
    std::vector<double> table ((size_t) (zeros * res) + 2);
    for (size_t i = 0; i < table.size(); ++i)
    {
        const double u = (double) i / res;
        const double sinc = u < 1.0e-9 ? 1.0 : std::sin (kPi * u) / (kPi * u);
        const double a = kPi * u / zeros; // 0..pi
        const double win = 0.35875 + 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) + 0.01168 * std::cos (3 * a);
        table[i] = sinc * win;
    }
    auto kernel = [&] (double u) // u in input samples (scaled by cut)
    {
        u = std::abs (u) * cut;
        if (u >= zeros)
            return 0.0;
        const double p = u * res;
        const size_t i = (size_t) p;
        const double f = p - (double) i;
        return table[i] * (1.0 - f) + table[i + 1] * f;
    };
    const size_t outLen = std::max<size_t> (1, (size_t) std::llround ((double) in.size() * ratio));
    std::vector<double> out (outLen);
    const double half = zeros / cut;
    for (size_t j = 0; j < outLen; ++j)
    {
        const double centre = (double) j / ratio;
        const long lo = (long) std::ceil (centre - half), hi = (long) std::floor (centre + half);
        double acc = 0.0;
        for (long k = lo; k <= hi; ++k)
            if (k >= 0 && k < (long) in.size())
                acc += in[(size_t) k] * kernel ((double) k - centre);
        out[j] = acc * cut;
    }
    return out;
}

Kernels buildKernels (const SourceIr& src, const IrEdit& edit, double hostRate)
{
    Kernels k;
    if (src.empty())
        return k;
    const int nch = (int) src.channels.size();
    auto ch = [&] (int i)
    {
        std::vector<double> v (src.channels[(size_t) std::min (i, nch - 1)].begin(), src.channels[(size_t) std::min (i, nch - 1)].end());
        return v;
    };
    int format = edit.format;
    if (format == kFormatAuto)
        format = nch >= 4 ? kFormatTrueStereo : nch >= 2 ? kFormatStereo : kFormatMono;
    if (format == kFormatTrueStereo && nch < 4)
        format = kFormatStereo;
    if (format == kFormatMono)
    {
        std::vector<double> m = ch (0);
        for (int c = 1; c < nch; ++c)
        {
            const auto o = ch (c);
            if (o.size() > m.size())
                m.resize (o.size(), 0.0);
            for (size_t i = 0; i < o.size(); ++i)
                m[i] += o[i];
        }
        for (auto& v : m)
            v /= (double) nch;
        k[0] = m;
        k[3] = m;
    }
    else if (format == kFormatStereo)
    {
        k[0] = ch (0);
        k[3] = nch >= 4 ? ch (3) : ch (1);
    }
    else
    {
        k[0] = ch (0); // L -> L
        k[2] = ch (1); // L -> R  (out R, in L)
        k[1] = ch (2); // R -> L  (out L, in R)
        k[3] = ch (3); // R -> R
    }

    const double ratio = hostRate / src.sampleRate * edit.stretchPercent / 100.0;
    const int startSamples = (int) std::lround (std::max (0.0, edit.startMs) * 0.001 * hostRate);
    const double lengthFrac = std::clamp (edit.lengthPercent, 1.0, 100.0) / 100.0;

    for (auto& v : k)
    {
        if (v.empty())
            continue;
        if (std::abs (ratio - 1.0) > 1.0e-9)
            v = resample (v, ratio);
        const int s = std::min ((int) v.size() - 1, startSamples);
        if (s > 0)
            v.erase (v.begin(), v.begin() + s);
        if (lengthFrac < 1.0)
        {
            const size_t keep = std::max<size_t> (16, (size_t) ((double) v.size() * lengthFrac));
            if (keep < v.size())
            {
                v.resize (keep);
                const size_t fade = std::max<size_t> (8, keep * 15 / 100);
                for (size_t i = 0; i < fade; ++i)
                    v[keep - 1 - i] *= 0.5 - 0.5 * std::cos (kPi * (double) i / (double) fade);
            }
        }
        if ((int) v.size() > kMaxIrSamples)
        {
            v.resize ((size_t) kMaxIrSamples);
            const size_t fade = (size_t) kMaxIrSamples / 20;
            for (size_t i = 0; i < fade; ++i)
                v[v.size() - 1 - i] *= 0.5 - 0.5 * std::cos (kPi * (double) i / (double) fade);
        }
        if (edit.reverse)
            std::reverse (v.begin(), v.end());
    }
    if (edit.normalize)
    {
        // unit average output power for uncorrelated unit-power inputs
        const double eL = energy (k[0]) + energy (k[1]), eR = energy (k[2]) + energy (k[3]);
        const double e = 0.5 * (eL + eR);
        if (e > 1.0e-20)
            for (auto& v : k)
                for (auto& x : v)
                    x /= std::sqrt (e);
    }
    return k;
}

std::vector<float> peakEnvelope (const Kernels& k, int points)
{
    std::vector<float> env ((size_t) points, 0.0f);
    size_t len = 0;
    for (const auto& v : k)
        len = std::max (len, v.size());
    if (len == 0)
        return env;
    float top = 1.0e-12f;
    for (const auto& v : k)
        for (size_t i = 0; i < v.size(); ++i)
        {
            const size_t b = std::min ((size_t) points - 1, i * (size_t) points / len);
            env[b] = std::max (env[b], (float) std::abs (v[i]));
            top = std::max (top, env[b]);
        }
    for (auto& v : env)
        v /= top;
    return env;
}
} // namespace ofx::impulseresponseloader
