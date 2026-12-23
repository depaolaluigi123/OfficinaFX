// Acoustic Feedback Suppressor suppressor DSP: STFT-based detection of persistent narrow peaks, IIR peaking notches. GPLv3.
#pragma once

#include "FeedbackSuppressorIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/Stft.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace ofx::feedbacksuppressor
{
struct DetectorSettings
{
    bool live = true;
    double sensitivity = 50.0;   // 0..100
    double depthDb = -18.0;      // negative
    double widthOct = 0.05;
    double releaseSec = 5.0;
    int maxNotches = 12;
};

struct Notch
{
    bool active = false, locked = false, fixed = false;
    double freq = 0.0, targetDb = 0.0, curDb = 0.0, lastSeen = 0.0;
    dsp::Biquad bq[2];
};

class Engine
{
public:
    static constexpr int kHistory = 5;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        order = sampleRate > 64000.0 ? 12 : 11;
        stft.prepare (order, 4);
        N = 1 << order;
        nb = N / 2 + 1;
        for (auto& h : hist)
            h.assign ((size_t) nb, 0.0);
        pw.assign ((size_t) nb, 0.0);
        prefix.assign ((size_t) nb + 1, 0.0);
        cand.assign ((size_t) nb, 0);
        cnt.assign ((size_t) nb, 0);
        cntNew.assign ((size_t) nb, 0);
        clearAll();
        time = 0.0;
        head = 0;
    }

    void clearAll()
    {
        for (auto& n : notches)
        {
            n.active = n.locked = n.fixed = false;
            n.curDb = n.targetDb = 0.0;
            n.bq[0].reset();
            n.bq[1].reset();
        }
        std::fill (cnt.begin(), cnt.end(), 0);
    }

    void toggleLock (int i) { if (notches[i].active) notches[i].locked = ! notches[i].locked; }
    void remove (int i)
    {
        notches[i].active = notches[i].locked = notches[i].fixed = false;
        notches[i].curDb = notches[i].targetDb = 0.0;
        notches[i].bq[0].reset();
        notches[i].bq[1].reset();
    }

    int countActive() const noexcept
    {
        int c = 0;
        for (const auto& n : notches)
            c += n.active ? 1 : 0;
        return c;
    }
    const Notch& getNotch (int i) const noexcept { return notches[i]; }
    int getLatencySamples() const noexcept { return 0; }

    /** Feeds the analysis path with the (mono) input sample. */
    void analyse (float x, const DetectorSettings& s) noexcept
    {
        cfg = &s;
        stft.process (x, [this] (dsp::Cpx* b, int n) { frame (b, n); });
        time += 1.0 / fs;
    }

    /** Applies the notches to one stereo sample pair (or only channel 0). Call coefficient update once per block. */
    void process (double& l, double& r, bool stereo) noexcept
    {
        for (auto& n : notches)
            if (n.active)
            {
                l = n.bq[0].process (l);
                if (stereo)
                    r = n.bq[1].process (r);
            }
    }

    /** Moves depths towards their targets, handles release, refreshes coefficients (every ~32 samples). */
    void updateNotches (int numSamples, const DetectorSettings& s) noexcept
    {
        const double step = 400.0 * numSamples / fs; // dB per update
        const double q = 1.0 / (2.0 * std::sinh (0.34657359 * s.widthOct)); // ln2/2 * BW
        for (auto& n : notches)
        {
            if (! n.active)
                continue;
            const bool releasing = s.live && ! n.locked && ! n.fixed && time - n.lastSeen > s.releaseSec;
            n.targetDb = releasing ? 0.0 : s.depthDb;
            const double d = n.targetDb - n.curDb;
            const bool moving = std::abs (d) > 1.0e-6;
            if (moving)
                n.curDb += std::clamp (d, -step, step);
            if (n.targetDb == 0.0 && n.curDb > -0.05)
            {
                remove ((int) (&n - notches));
                continue;
            }
            const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, n.freq, q, n.curDb);
            n.bq[0].setCoeffs (c);
            n.bq[1].setCoeffs (c);
        }
    }

private:
    bool hasCand (int k) const noexcept
    {
        for (int j = k - 2; j <= k + 2; ++j)
            if (j > 0 && j < nb && cand[(size_t) j])
                return true;
        return false;
    }

    void frame (dsp::Cpx* b, int) noexcept
    {
        const auto& s = *cfg;
        const double df = fs / N;
        auto& cur = hist[(size_t) head];
        for (int k = 0; k < nb; ++k)
        {
            pw[(size_t) k] = b[k].re * b[k].re + b[k].im * b[k].im;
            cur[(size_t) k] = pw[(size_t) k];
        }
        prefix[0] = 0.0;
        for (int k = 0; k < nb; ++k)
            prefix[(size_t) k + 1] = prefix[(size_t) k] + pw[(size_t) k];
        const double thr = std::pow (10.0, (30.0 - 0.18 * s.sensitivity - (s.live ? 0.0 : 4.0)) / 10.0);
        const int minFrames = s.live ? 5 : 3;
        const double absFloor = std::pow (3.0e-5 * N / 4.0, 2.0); // about -90 dBFS sine
        const int kLo = std::max (3, (int) std::ceil (100.0 / df)), kHi = std::min (nb - 20, (int) (0.45 * fs / df));
        const auto& old = hist[(size_t) ((head + kHistory - 3) % kHistory)];

        std::fill (cand.begin(), cand.end(), (char) 0);
        for (int k = kLo; k <= kHi; ++k)
        {
            const double p = pw[(size_t) k];
            if (p < pw[(size_t) k - 1] || p < pw[(size_t) k + 1] || p < absFloor)
                continue;
            const int lo = std::max (0, k - 16), hi = std::min (nb - 1, k + 16);
            const double all = prefix[(size_t) hi + 1] - prefix[(size_t) lo];
            const int ilo = std::max (0, k - 3), ihi = std::min (nb - 1, k + 3);
            const double inner = prefix[(size_t) ihi + 1] - prefix[(size_t) ilo];
            const int num = (hi - lo + 1) - (ihi - ilo + 1);
            if (num <= 0)
                continue;
            const double bg = std::max (1.0e-30, (all - inner) / num);
            if (p / bg < thr)
                continue;
            if (s.live)
            {
                const double prev = std::max ({ old[(size_t) k - 1], old[(size_t) k], old[(size_t) k + 1] });
                if (p < 0.5 * prev) // decaying, not a feedback build-up
                    continue;
            }
            cand[(size_t) k] = 1;
        }
        for (int k = 0; k < nb; ++k)
        {
            if (cand[(size_t) k])
            {
                int m = cnt[(size_t) k];
                if (k > 0) m = std::max (m, cnt[(size_t) k - 1]);
                if (k + 1 < nb) m = std::max (m, cnt[(size_t) k + 1]);
                cntNew[(size_t) k] = m + 1;
            }
            else
                cntNew[(size_t) k] = 0;
        }
        cnt.swap (cntNew);
        for (int k = kLo; k <= kHi; ++k)
        {
            if (! cand[(size_t) k] || cnt[(size_t) k] < minFrames)
                continue;
            if (s.live && (hasCand (k / 2) || (hasCand (2 * k) && hasCand (3 * k)))) // harmonic series: music
                continue;
            const double a = std::log (pw[(size_t) k - 1] + 1.0e-30), c0 = std::log (pw[(size_t) k] + 1.0e-30),
                         c = std::log (pw[(size_t) k + 1] + 1.0e-30);
            const double den = a - 2.0 * c0 + c;
            const double delta = den < -1.0e-12 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0;
            report ((k + delta) * df, s, df);
        }
        head = (head + 1) % kHistory;
    }

    void report (double f, const DetectorSettings& s, double df) noexcept
    {
        const double tolOct = std::max (s.widthOct * 0.75, 2.0 * df / f * 1.4427);
        for (auto& n : notches)
            if (n.active && std::abs (std::log2 (f / n.freq)) < tolOct)
            {
                n.lastSeen = time;
                return;
            }
        const int limit = std::min (kMaxSlots, s.maxNotches);
        int slot = -1;
        for (int i = 0; i < limit && slot < 0; ++i)
            if (! notches[i].active)
                slot = i;
        if (slot < 0 && s.live)
        {
            double oldest = 1.0e30;
            for (int i = 0; i < limit; ++i)
                if (! notches[i].locked && ! notches[i].fixed && notches[i].lastSeen < oldest)
                {
                    oldest = notches[i].lastSeen;
                    slot = i;
                }
            if (slot >= 0)
                remove (slot);
        }
        if (slot < 0)
            return;
        auto& n = notches[slot];
        n.active = true;
        n.locked = false;
        n.fixed = ! s.live;
        n.freq = f;
        n.lastSeen = time;
        n.curDb = 0.0;
        n.targetDb = s.depthDb;
        n.bq[0].reset();
        n.bq[1].reset();
    }

    double fs = 44100.0, time = 0.0;
    int order = 11, N = 2048, nb = 1025, head = 0;
    dsp::Stft stft;
    const DetectorSettings* cfg = nullptr;
    std::vector<double> hist[kHistory], pw, prefix;
    std::vector<char> cand;
    std::vector<int> cnt, cntNew;
    Notch notches[kMaxSlots];
};
} // namespace ofx::feedbacksuppressor
