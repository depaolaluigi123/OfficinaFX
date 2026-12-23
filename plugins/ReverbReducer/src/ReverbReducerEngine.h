// Reverb Tail Adjuster DSP: late-reverberation power estimated from a decaying copy of the earlier spectrum. GPLv3.
// Public techniques only: exponential-decay statistical model (T_d delay), Wiener-like direct gain.
#pragma once

#include <ofx/dsp/Math.h>
#include <ofx/dsp/Stft.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace ofx::reverbreducer
{
inline constexpr int kMaxBins = 2049;
inline constexpr int kHist = 16;
inline constexpr double kDelaySec = 0.05;   // T_d: start of the late reverberation
inline constexpr double kDirectFloor = 0.1; // lowest direct-path gain (-20 dB)

/** Settings that shape the per-bin gains. Doubles only so two of them can be compared with memcmp. */
struct ShapeKey
{
    double xoLM = 300, xoMH = 3000, red[3] = {}, enh[3] = {}, bandDb[3] = {};
    bool same (const ShapeKey& o) const noexcept { return std::memcmp (this, &o, sizeof (ShapeKey)) == 0; }
};

/** Per-bin gain on the reverberant component and per-bin band output gain. Bands cross over smoothly
    (smoothstep in log frequency over +-0.5 octave): weights sum to one. */
struct Shape
{
    std::vector<double> gReverb, gBand;
    ShapeKey key;
    double fs = 0;
    int nb = 0;
    bool valid = false;

    void prepare() { gReverb.assign (kMaxBins, 1.0); gBand.assign (kMaxBins, 1.0); }

    static double smooth01 (double t) { t = std::clamp (t, 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

    void update (const ShapeKey& k, double sampleRate, int bins)
    {
        if (valid && k.same (key) && sampleRate == fs && bins == nb)
            return;
        key = k;
        fs = sampleRate;
        nb = bins;
        valid = true;
        const double df = sampleRate / ((bins - 1) * 2);
        double gr[3], gb[3];
        for (int b = 0; b < 3; ++b)
        {
            const double reduceGain = std::pow (10.0, -30.0 * k.red[b] * 0.01 / 20.0); // 100 % = -30 dB
            const double enhanceGain = std::pow (10.0, 12.0 * k.enh[b] * 0.01 / 20.0);  // 100 % = +12 dB
            gr[b] = reduceGain * enhanceGain; // net gain of the reverberant component
            gb[b] = std::pow (10.0, k.bandDb[b] / 20.0);
        }
        for (int i = 0; i < bins; ++i)
        {
            const double f = std::max (1.0, i * df);
            const double a = smooth01 (0.5 + std::log2 (f / k.xoLM));
            const double bb = smooth01 (0.5 + std::log2 (f / k.xoMH));
            const double wL = 1.0 - a, wH = a * bb, wM = a * (1.0 - bb);
            gReverb[(size_t) i] = wL * gr[0] + wM * gr[1] + wH * gr[2];
            gBand[(size_t) i] = wL * gb[0] + wM * gb[1] + wH * gb[2];
        }
    }
};

/** Estimates RT60 from free decays of the broadband energy envelope: after each onset, a line is fitted
    to the dB envelope from 0.1 s after the peak until the next onset or until it has fallen 45 dB. */
class Rt60Estimator
{
public:
    void reset() noexcept { *this = Rt60Estimator(); }
    double get() const noexcept { return estimate; }

    void push (double yDb, double hopSec) noexcept
    {
        const double rise = yDb - std::min (prev1, prev2);
        const bool onset = rise > 6.0 && yDb > prev1;
        if (onset)
        {
            finish();
            peak = yDb;
            t = 0.0;
            active = true;
        }
        else if (active)
        {
            t += hopSec;
            if (yDb > peak) peak = yDb;
            if (t >= 0.1)
            {
                n += 1.0; st += t; sy += yDb; stt += t * t; sty += t * yDb;
                if (n == 1.0) first = yDb;
                last = yDb;
            }
            if (yDb < peak - 45.0 || t > 4.0)
            {
                finish();
                active = false;
            }
        }
        prev2 = prev1;
        prev1 = yDb;
    }

private:
    void finish() noexcept
    {
        if (active && n >= 8.0 && first - last >= 15.0)
        {
            const double den = n * stt - st * st;
            if (den > 1.0e-12)
            {
                const double slope = (n * sty - st * sy) / den; // dB per second
                if (slope < -5.0)
                {
                    const double rt = std::clamp (-60.0 / slope, 0.2, 6.0);
                    estimate = found ? 0.6 * estimate + 0.4 * rt : rt;
                    found = true;
                }
            }
        }
        n = st = sy = stt = sty = 0.0;
    }

    double estimate = 0.8, prev1 = -300.0, prev2 = -300.0, peak = -300.0, t = 0.0;
    double n = 0.0, st = 0.0, sy = 0.0, stt = 0.0, sty = 0.0, first = 0.0, last = 0.0;
    bool active = false, found = false;
};

struct FrameContext
{
    const Shape* shape = nullptr;
    double fs = 44100.0, rt60 = 0.8, smoothing = 0.5;
    int listen = 0; // 0 output, 1 reverb only, 2 direct only
};

class Channel
{
public:
    void prepare (int order)
    {
        stft.prepare (order, 4);
        N = 1 << order;
        nb = N / 2 + 1;
        for (auto& h : hist)
            h.assign ((size_t) nb, 0.0);
        ps.assign ((size_t) nb, 0.0);
        psf.assign ((size_t) nb, 0.0);
        pr.assign ((size_t) nb + 1, 0.0);
        gd.assign ((size_t) nb, 1.0);
        reset();
    }

    void reset() noexcept
    {
        stft.reset();
        for (auto& h : hist)
            std::fill (h.begin(), h.end(), 0.0);
        std::fill (ps.begin(), ps.end(), 0.0);
        std::fill (gd.begin(), gd.end(), 1.0);
        head = 0;
        frames = 0;
        rt.reset();
    }

    int getLatencySamples() const noexcept { return stft.getLatencySamples(); }
    double getRt60() const noexcept { return rt.get(); }

    float process (float x, const FrameContext& c) noexcept
    {
        return stft.process (x, [&] (dsp::Cpx* b, int n) { frame (b, n, c); });
    }

private:
    void frame (dsp::Cpx* bins, int, const FrameContext& c) noexcept
    {
        const double hopSec = (N / 4) / c.fs;
        const int Nd = std::clamp ((int) std::lround (kDelaySec / hopSec), 1, kHist - 1);
        const double rho = std::exp (-2.0 * (3.0 * std::log (10.0) / c.rt60) * Nd * hopSec);
        const double aT = 0.5 + 0.3 * c.smoothing;
        const int r = (int) std::lround (2.0 + 8.0 * c.smoothing); // +-r bins: a wide average keeps the power ratio stable
        double eTot = 0.0;
        for (int k = 0; k < nb; ++k)
        {
            const double p = bins[k].re * bins[k].re + bins[k].im * bins[k].im;
            eTot += p;
            ps[(size_t) k] = aT * ps[(size_t) k] + (1.0 - aT) * p;
        }
        pr[0] = 0.0;
        for (int k = 0; k < nb; ++k)
            pr[(size_t) k + 1] = pr[(size_t) k] + ps[(size_t) k];
        for (int k = 0; k < nb; ++k) // box average across +-r bins
        {
            const int lo = std::max (0, k - r), hi = std::min (nb - 1, k + r);
            psf[(size_t) k] = (pr[(size_t) hi + 1] - pr[(size_t) lo]) / (hi - lo + 1);
        }
        hist[(size_t) head] = psf;
        const auto& prev = hist[(size_t) ((head + kHist - Nd) % kHist)];
        head = (head + 1) % kHist;
        ++frames;
        rt.push (10.0 * std::log10 (eTot + 1.0e-20), hopSec);

        const double tauAtt = (2.0 + 18.0 * c.smoothing) * 1.0e-3, tauRel = (10.0 + 90.0 * c.smoothing) * 1.0e-3;
        const double cAtt = 1.0 - std::exp (-hopSec / tauAtt), cRel = 1.0 - std::exp (-hopSec / tauRel);
        for (int k = 0; k < nb; ++k)
        {
            double target = 1.0;
            const double p = psf[(size_t) k], pv = prev[(size_t) k];
            if (frames > Nd + 1 && pv > 1.0e-20 && p > 1.0e-20)
            {
                // a tail only decays: stationary or rising energy is not treated as reverberation
                const double q = p / pv;
                const double w = std::clamp (2.0 * (1.0 - q) / (1.0 - rho), 0.0, 1.0);
                target = std::clamp (1.0 - rho * pv * w / p, kDirectFloor, 1.0);
            }
            double& g = gd[(size_t) k];
            g += (target - g) * (target > g ? cAtt + (1.0 - cAtt) * std::pow (target, 4.0) : cRel);
            g = std::clamp (g, kDirectFloor, 1.0);
            const double gTot = g + c.shape->gReverb[(size_t) k] * (1.0 - g);
            double out = gTot * c.shape->gBand[(size_t) k];
            if (c.listen == 1)
                out = 1.0 - g;
            else if (c.listen == 2)
                out = g;
            bins[k].re *= out;
            bins[k].im *= out;
        }
    }

    dsp::Stft stft;
    int N = 2048, nb = 1025, head = 0, frames = 0;
    std::vector<double> hist[kHist], ps, psf, pr, gd;
    Rt60Estimator rt;
};
} // namespace ofx::reverbreducer
