// Officina Hum Reducer - harmonic notch comb, adaptive sinusoid subtraction, high-pass and mains tracker. GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::humreducer
{
constexpr int kMaxHarm = 16;

struct HumSettings
{
    double f0 = 50.0;
    int harmonics = 8;
    bool includeEven = true;
    bool adaptive = false;
    double q = 10.0;               // bandwidth of every notch = f0 / q (Hz)
    double depthDb[kMaxHarm] = {}; // negative dB per harmonic index 0..15
    bool hpfOn = false;
    double hpfFreq = 40.0;
    int hpfSlope = 1; // 0: 12, 1: 24, 2: 48 dB/oct
};

/** Notch with finite depth: numerator damping scaled by d (d = 0 is a full notch). The -3 dB width stays 1/Q. */
inline dsp::BiquadCoeffs makeDepthNotch (double fs, double f, double q, double depthDb)
{
    const double w0 = 2.0 * dsp::kPi * f / fs;
    const double alpha = std::sin (w0) / (2.0 * q);
    const double d = std::pow (10.0, depthDb / 20.0);
    const double a0 = 1.0 + alpha;
    dsp::BiquadCoeffs c;
    c.b0 = (1.0 + alpha * d) / a0;
    c.b1 = -2.0 * std::cos (w0) / a0;
    c.b2 = (1.0 - alpha * d) / a0;
    c.a1 = c.b1;
    c.a2 = (1.0 - alpha) / a0;
    return c;
}

class HumChannel
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : comb)
            b.reset();
        for (auto& b : hpf)
            b.reset();
        for (int k = 0; k < kMaxHarm; ++k)
        {
            zr[k] = 1.0;
            zi[k] = 0.0;
            wc[k] = ws[k] = 0.0;
        }
        tonePhase = 0.0;
        renorm = 0;
        cachedValid = false;
    }

    void configure (const HumSettings& s)
    {
        const bool change = ! cachedValid || std::abs (s.f0 - cached.f0) > 1.0e-5 || s.harmonics != cached.harmonics
                            || s.includeEven != cached.includeEven || std::abs (s.q - cached.q) > 1.0e-9
                            || s.hpfOn != cached.hpfOn || std::abs (s.hpfFreq - cached.hpfFreq) > 1.0e-6
                            || s.hpfSlope != cached.hpfSlope || depthChanged (s);
        cur = s;
        if (! change)
            return;
        cached = s;
        cachedValid = true;
        nActive = 0;
        const double bw = s.f0 / s.q;
        for (int k = 1; k <= s.harmonics && k <= kMaxHarm; ++k)
        {
            if (! s.includeEven && (k % 2) == 0)
                continue;
            const double f = k * s.f0;
            if (f > 0.45 * fs)
                break;
            active[nActive] = k;
            depth[nActive] = s.depthDb[k - 1];
            comb[nActive].setCoeffs (makeDepthNotch (fs, f, f / bw, depth[nActive]));
            const double g = 1.0 - std::pow (10.0, depth[nActive] / 20.0);
            gk[nActive] = g;
            const double inc = 2.0 * dsp::kPi * f / fs;
            dr[nActive] = std::cos (inc);
            di[nActive] = std::sin (inc);
            ++nActive;
        }
        mu = 2.0 * dsp::kPi * bw / fs;
        toneInc = 2.0 * dsp::kPi * s.f0 / fs;
        nHpf = 0;
        if (s.hpfOn)
        {
            static const double q12[1] = { 0.70710678 };
            static const double q24[2] = { 0.54119610, 1.3065630 };
            static const double q48[4] = { 0.50979558, 0.60134489, 0.89997622, 2.5629154 };
            const double* qs = s.hpfSlope == 0 ? q12 : (s.hpfSlope == 1 ? q24 : q48);
            nHpf = s.hpfSlope == 0 ? 1 : (s.hpfSlope == 1 ? 2 : 4);
            for (int i = 0; i < nHpf; ++i)
                hpf[i].setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, s.hpfFreq, qs[i]));
        }
    }

    /** Returns the processed sample; `pre` receives the signal before filtering (input + test tone). */
    double process (double x, bool tone, double& pre) noexcept
    {
        if (tone)
        {
            x += 0.0316 * std::sin (tonePhase);
            tonePhase += toneInc;
            if (tonePhase > 2.0 * dsp::kPi)
                tonePhase -= 2.0 * dsp::kPi;
        }
        pre = x;
        for (int i = 0; i < nHpf; ++i)
            x = hpf[i].process (x);
        if (! cur.adaptive)
        {
            for (int i = 0; i < nActive; ++i)
                x = comb[i].process (x);
            return x;
        }
        double est = 0.0, sub = 0.0;
        for (int i = 0; i < nActive; ++i)
        {
            const double e = wc[i] * zr[i] + ws[i] * zi[i];
            est += e;
            sub += gk[i] * e;
        }
        const double err = x - est;
        for (int i = 0; i < nActive; ++i)
        {
            wc[i] += mu * err * zr[i];
            ws[i] += mu * err * zi[i];
            const double r = zr[i] * dr[i] - zi[i] * di[i];
            zi[i] = zr[i] * di[i] + zi[i] * dr[i];
            zr[i] = r;
        }
        if (++renorm >= 512)
        {
            renorm = 0;
            for (int i = 0; i < nActive; ++i)
            {
                const double m = 1.0 / std::sqrt (zr[i] * zr[i] + zi[i] * zi[i]);
                zr[i] *= m;
                zi[i] *= m;
            }
        }
        return x - sub;
    }

private:
    bool depthChanged (const HumSettings& s) const
    {
        for (int k = 0; k < kMaxHarm; ++k)
            if (std::abs (s.depthDb[k] - cached.depthDb[k]) > 1.0e-9)
                return true;
        return false;
    }

    double fs = 44100.0;
    dsp::Biquad comb[kMaxHarm], hpf[4];
    int active[kMaxHarm] = {}, nActive = 0, nHpf = 0, renorm = 0;
    double depth[kMaxHarm] = {}, gk[kMaxHarm] = {}, zr[kMaxHarm] = {}, zi[kMaxHarm] = {}, dr[kMaxHarm] = {},
           di[kMaxHarm] = {}, wc[kMaxHarm] = {}, ws[kMaxHarm] = {}, mu = 0.0, tonePhase = 0.0, toneInc = 0.0;
    HumSettings cached, cur;
    bool cachedValid = false;
};

/** Background mains-frequency tracker: scores 45..65 Hz candidates (harmonics 1..3) on a decimated 1 s window,
    a few candidate/harmonic pairs per decimated sample, so the cost per input sample is small and bounded. */
class HumTracker
{
public:
    static constexpr int kWin = 1024, kCand = 201, kHarm = 3;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dec = std::max (1, (int) std::lround (fs / 2000.0));
        fd = fs / dec;
        ring.assign (kWin, 0.0);
        snap.assign (kWin, 0.0);
        hann.resize (kWin);
        for (int i = 0; i < kWin; ++i)
            hann[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * dsp::kPi * (i + 0.5) / kWin);
        energy.assign (kCand, 0.0);
        reset();
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0);
        std::fill (energy.begin(), energy.end(), 0.0);
        acc = 0.0;
        accN = 0;
        pos = 0;
        filled = 0;
        running = false;
        pair = 0;
        estimate = 0.0;
        confidence = 0.0;
    }

    /** Feed one (mono) input sample. */
    void push (double x, double sensitivity) noexcept
    {
        acc += x;
        if (++accN < dec)
            return;
        ring[(size_t) pos] = acc / dec;
        pos = (pos + 1) % kWin;
        filled = std::min (filled + 1, kWin);
        acc = 0.0;
        accN = 0;
        if (! running && filled >= kWin)
        {
            double mean = 0.0;
            for (int i = 0; i < kWin; ++i)
                mean += ring[(size_t) ((pos + i) % kWin)];
            mean /= kWin;
            for (int i = 0; i < kWin; ++i)
                snap[(size_t) i] = (ring[(size_t) ((pos + i) % kWin)] - mean) * hann[(size_t) i];
            std::fill (energy.begin(), energy.end(), 0.0);
            pair = 0;
            running = true;
        }
        if (running)
            for (int s = 0; s < 2 && running; ++s)
                stepPair (sensitivity);
    }

    double getEstimate() const noexcept { return estimate; }
    double getConfidence() const noexcept { return confidence; }

private:
    void stepPair (double sensitivity) noexcept
    {
        const int j = pair / kHarm, h = pair % kHarm + 1;
        const double f = 45.0 + 0.1 * j;
        const double w = 2.0 * dsp::kPi * f * h / fd;
        const double cr = std::cos (w), ci = -std::sin (w);
        double zr = 1.0, zi = 0.0, sr = 0.0, si = 0.0;
        for (int i = 0; i < kWin; ++i)
        {
            sr += snap[(size_t) i] * zr;
            si += snap[(size_t) i] * zi;
            const double r = zr * cr - zi * ci;
            zi = zr * ci + zi * cr;
            zr = r;
        }
        energy[(size_t) j] += (sr * sr + si * si) / (double) h; // lower weight for upper harmonics
        if (++pair >= kCand * kHarm)
        {
            running = false;
            int best = 0;
            double sum = 0.0;
            for (int k = 0; k < kCand; ++k)
            {
                sum += energy[(size_t) k];
                if (energy[(size_t) k] > energy[(size_t) best])
                    best = k;
            }
            const double mean = sum / kCand;
            const double ratio = mean > 1.0e-18 ? energy[(size_t) best] / mean : 0.0;
            double frac = 0.0;
            if (best > 0 && best < kCand - 1)
            {
                const double a = energy[(size_t) best - 1], b = energy[(size_t) best], c = energy[(size_t) best + 1];
                const double den = a - 2.0 * b + c;
                if (den < 0.0)
                    frac = std::clamp (0.5 * (a - c) / den, -0.5, 0.5);
            }
            confidence = ratio;
            // Accept only a clear peak: stricter when the sensitivity is low.
            if (ratio >= 4.0 + 20.0 * (1.0 - sensitivity))
                estimate = 45.0 + 0.1 * (best + frac);
        }
    }

    double fs = 44100.0, fd = 2000.0, acc = 0.0, estimate = 0.0, confidence = 0.0;
    int dec = 22, accN = 0, pos = 0, filled = 0, pair = 0;
    bool running = false;
    std::vector<double> ring, snap, hann, energy;
};
} // namespace ofx::humreducer
