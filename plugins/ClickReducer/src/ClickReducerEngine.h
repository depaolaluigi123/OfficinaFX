// Officina Click Reducer - detection and repair engine (one instance per channel). GPLv3.
// Detection: residual of a block-adaptive linear predictor (Levinson-Durbin on a Hann window), compared with a
// running mean of its magnitude. Repair: least-squares autoregressive interpolation of the corrupted samples
// (banded Cholesky), linear fallback for long or over-budget regions. Pops: low band (< 120 Hz) interpolation.
#pragma once

#include "ClickReducerGraphData.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::clickreducer
{
struct EngineParams
{
    bool master = true, popOn = false, clickOn = true, crackleOn = false, dialogue = false, removedOnly = false;
    float popThrDb = 18.0f, popSens = 0.5f, clickThrDb = 20.0f, clickSens = 0.5f, crackleThrDb = 14.0f,
          crackleSens = 0.5f;
    float shape = 0.5f, reduction = 1.0f, voiceThr = 0.6f, lowFreq = 20.0f, highFreq = 20000.0f;
};

class Channel
{
public:
    static constexpr int kOrder = 24;
    static constexpr int kWin = 512;
    static constexpr int kMaxLs = 160;
    static constexpr int kGap = 12;
    static constexpr double kFloor = 3.0e-5;
    static constexpr long long kLpcReuse = 40;
    static constexpr int kLow1 = 12, kLow2 = 16; // reduced orders used for short low-threshold repairs

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        latency = (int) std::ceil (0.04 * fs);
        int r = 1;
        while (r < latency + 2048)
            r <<= 1;
        ring = r;
        mask = r - 1;
        buf.assign ((size_t) r, 0.0);
        raw.assign ((size_t) r, 0.0f);
        lbRing.assign ((size_t) r, 0.0f);
        mat.assign ((size_t) (kMaxLs * kMaxLs), 0.0);
        hann.resize (kWin);
        for (int i = 0; i < kWin; ++i)
            hann[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * dsp::kPi * (i + 0.5) / kWin);
        win.assign (kWin, 0.0);
        aeRing.assign ((size_t) r, 0.0f);
        done.assign ((size_t) r, 0);
        dec = std::max (1, (int) std::lround (fs / 8000.0));
        decBuf.assign (512, 0.0);
        lp.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, 120.0, 0.7071));
        crackleMax = std::max (4, (int) std::lround (0.00025 * fs));
        popMargin = std::max (2, (int) std::lround (0.002 * fs));
        popDelay = (int) std::lround (1.4142 / (2.0 * dsp::kPi * 120.0) * fs); // low-frequency group delay of the 120 Hz low-pass
        aUp = 1.0 - std::exp (-1.0 / (0.003 * fs));
        aDown = 1.0 - std::exp (-1.0 / (0.03 * fs));
        aSlow = 1.0 - std::exp (-1.0 / (0.5 * fs));
        aPopFast = 1.0 - std::exp (-1.0 / (0.3 * fs));
        aPopSlow = 1.0 - std::exp (-1.0 / (3.0 * fs));
        colLen = std::max (1, (int) std::lround (kColumnSeconds * fs));
        int pc = 8;
        while (pc < latency / colLen + 6)
            pc <<= 1;
        pend.assign ((size_t) pc, Column {});
        pendMask = pc - 1;
        queue.assign (512, Column {});
        reset();
    }

    int getLatency() const noexcept { return latency; }

    void reset() noexcept
    {
        std::fill (buf.begin(), buf.end(), 0.0);
        std::fill (raw.begin(), raw.end(), 0.0f);
        std::fill (lbRing.begin(), lbRing.end(), 0.0f);
        lp.reset();
        n = 0;
        sigma = 0.0;
        popMean = 0.0;
        std::fill (std::begin (aDet), std::end (aDet), 0.0);
        hopCnt = perCnt = 0;
        voiced = false;
        hpState = lpState = 0.0;
        budget = 3.0e6;
        clickT = crackleT = popT = {};
        std::fill (aeRing.begin(), aeRing.end(), 0.0f);
        std::fill (done.begin(), done.end(), (std::uint8_t) 0);
        lpcEnd = -1000000;
        nLinear = nAr = 0;
        removedPeak = 0.0f;
        std::fill (pend.begin(), pend.end(), Column {});
        qw = qr = 0;
        outMin = outMax = inMin = inMax = remPk = 0.0f;
    }

    /** Next finished graph column (audio thread only, same thread as process()). */
    bool takeColumn (Column& c) noexcept
    {
        if (qr == qw)
            return false;
        c = queue[(size_t) (qr++ & 511)];
        return true;
    }

    /** Repairs done by interpolation / by the linear fallback since reset (diagnostics). */
    long long getArCount() const noexcept { return nAr; }
    long long getLinearCount() const noexcept { return nLinear; }

    /** Peak magnitude of the removed signal since the last call (linear). */
    float takeRemovedPeak() noexcept
    {
        const float v = removedPeak;
        removedPeak = 0.0f;
        return v;
    }

    float process (float xin, const EngineParams& P) noexcept
    {
        const float x = std::isfinite (xin) ? xin : 0.0f;
        const long long i = n;
        raw[ix (i)] = x;
        buf[ix (i)] = (double) x;
        const float lbv = (float) lp.process ((double) x);
        lbRing[ix (i)] = lbv;
        done[ix (i)] = 0;
        auto& col = pend[(size_t) ((i / colLen) & pendMask)];
        if (i % colLen == 0)
        {
            col = Column {};
            }
        if (P.master)
            detect (i, (double) x, (double) lbv, P);
        else
            clickT = crackleT = popT = {};
        {
            const double boost = (P.master && P.dialogue && voiced) ? 2.0 : 1.0;
            const float bdb = boost > 1.0 ? 6.0206f : 0.0f;
            col.popThr = (float) effectivePopThreshold (P.popThrDb) + bdb;
            col.clickThr = (float) effectiveThreshold (P.clickThrDb) + bdb;
            col.crackleThr = (float) effectiveThreshold (P.crackleThrDb) + bdb;
            col.boost = boost > 1.0 ? 1 : 0;
        }

        const long long o = i - latency;
        const double r = (double) raw[ix (o)], b = buf[ix (o)];
        removedPeak = std::max (removedPeak, (float) std::abs (r - b));
        double y = P.master ? (P.removedOnly ? r - b : b) : (P.removedOnly ? 0.0 : r);
        if (o >= 0)
        {
            const float ob = (float) (P.master ? b : r);
            if (o % colLen == 0)
            {
                inMin = inMax = (float) r;
                outMin = outMax = ob;
                remPk = 0.0f;
            }
            inMin = std::min (inMin, (float) r);
            inMax = std::max (inMax, (float) r);
            outMin = std::min (outMin, ob);
            outMax = std::max (outMax, ob);
            remPk = std::max (remPk, P.master ? (float) std::abs (r - b) : 0.0f);
            if ((o + 1) % colLen == 0)
            {
                Column c = pend[(size_t) ((o / colLen) & pendMask)];
                c.inMin = inMin;
                c.inMax = inMax;
                c.outMin = outMin;
                c.outMax = outMax;
                c.removed = remPk;
                c.popLevel = toDb (c.popLevel);
                c.clickLevel = toDb (c.clickLevel);
                pubCol = o / colLen + 1;
                if (qw - qr < 512)
                    queue[(size_t) (qw++ & 511)] = c;
            }
        }
        ++n;
        return (float) y;
    }

private:
    struct Tracker
    {
        bool active = false, blocked = false;
        long long start = 0, last = 0, qp = 0;
        double qa = 1.0e30;
        int chain = 0; // pieces cut so far from the current stretch
    };

    static float toDb (float ratio) noexcept { return 20.0f * std::log10 (std::max (ratio, 1.0e-3f)); }

    size_t ix (long long i) const noexcept { return (size_t) (i & (long long) mask); }

    // Returns true when a region closed; its extent is [s, e]. With split set (low thresholds) a region that grows
    // beyond lmax is not rejected: it is closed at the quietest residual sample of its last third, the piece is
    // repaired and the scan goes on after a few untouched samples.
    bool step (Tracker& t, long long i, double ae, double thrOn, double thrOff, int lmax, bool split, int gap,
               long long& s, long long& e) noexcept
    {
        if (! t.active)
        {
            if (ae > thrOn && ! t.blocked)
            {
                t.active = true;
                t.start = t.last = t.qp = i;
                t.qa = 1.0e30;
                t.chain = 0;
            }
            else if (ae < thrOff)
                t.blocked = false;
            return false;
        }
        if (ae > thrOff)
            t.last = i;
        if (split)
        {
            if (i - t.start >= lmax - lmax / 3 && ae < t.qa)
            {
                t.qa = ae;
                t.qp = i;
            }
            if (t.last - t.start + 1 > lmax)
            {
                // The cut stays at least 3 samples before the newest one, so that the rescan below always sees
                // the newest sample (above the off threshold, as it is what made the region too long) and the
                // defect goes on. A cut on the newest sample left nothing to rescan: the rest of the defect then
                // needed the on threshold again and stayed unrepaired, so more sensitivity (lower off threshold,
                // earlier cuts) could repair less.
                const long long c = std::min (std::max (t.qp, t.start + 3), i - 3);
                s = t.start;
                e = c - 3;
                // rescan what came after the cut, leaving the samples c-1 and c untouched
                t.active = false;
                for (long long j = c + 3; j <= i; ++j)
                {
                    const double a = (double) aeRing[ix (j)];
                    if (! t.active)
                    {
                        if (a > thrOff) // still the same defect: the hysteresis goes on after the cut
                        {
                            t.active = true;
                            t.start = t.last = t.qp = j;
                            t.qa = 1.0e30;
                        }
                    }
                    else if (a > thrOff)
                        t.last = j;
                }
                lastChain = ++t.chain;
                return true;
            }
        }
        else if (t.last - t.start + 1 > lmax)
        {
            t.active = false;
            t.blocked = true;
            return false;
        }
        if (i - t.last >= gap)
        {
            t.active = false;
            lastChain = t.chain;
            t.chain = 0;
            s = t.start;
            e = t.last;
            return true;
        }
        return false;
    }

    // Also leaves the order-12 and order-16 solutions of the recursion in snap (zero padded).
    static bool levinson (const double* w, int N, double* a, double (*snap)[kOrder]) noexcept
    {
        double r[kOrder + 1];
        for (int l = 0; l <= kOrder; ++l)
        {
            double s = 0.0;
            for (int k = l; k < N; ++k)
                s += w[k] * w[k - l];
            r[l] = s;
        }
        for (int k = 0; k < kOrder; ++k)
            snap[0][k] = snap[1][k] = 0.0;
        if (r[0] < 1.0e-10)
        {
            for (int k = 0; k < kOrder; ++k)
                a[k] = 0.0;
            return false;
        }
        r[0] = r[0] * (1.0 + 1.0e-9) + 1.0e-12;
        double err = r[0], tmp[kOrder + 1] = {}, aa[kOrder + 1] = {};
        for (int m = 1; m <= kOrder; ++m)
        {
            double acc = r[m];
            for (int j = 1; j < m; ++j)
                acc -= aa[j] * r[m - j];
            const double k = acc / err;
            for (int j = 1; j < m; ++j)
                tmp[j] = aa[j] - k * aa[m - j];
            for (int j = 1; j < m; ++j)
                aa[j] = tmp[j];
            aa[m] = k;
            err *= (1.0 - k * k);
            if (m == kLow1 || m == kLow2)
                for (int j = 1; j <= m; ++j)
                    snap[m == kLow1 ? 0 : 1][j - 1] = aa[j];
            if (err <= 1.0e-18)
            {
                for (int q = 0; q < 2; ++q)
                    if (m < (q == 0 ? kLow1 : kLow2))
                        for (int j = 1; j <= m; ++j)
                            snap[q][j - 1] = aa[j];
                break;
            }
        }
        for (int k = 0; k < kOrder; ++k)
            a[k] = aa[k + 1];
        return true;
    }

    bool lpcFrom (long long endExclusive, double* a) noexcept
    {
        if (reuseLpc && endExclusive >= lpcEnd && endExclusive - lpcEnd <= kLpcReuse)
        {
            std::copy (std::begin (aCache), std::end (aCache), a);
            std::copy (&snapCache[0][0], &snapCache[0][0] + 2 * kOrder, &snap[0][0]);
            return lpcOk;
        }
        lpcEnd = endExclusive;
        lpcOk = lpcFromUncached (endExclusive, a);
        std::copy (a, a + kOrder, aCache);
        std::copy (&snap[0][0], &snap[0][0] + 2 * kOrder, &snapCache[0][0]);
        return lpcOk;
    }

    bool lpcFromUncached (long long endExclusive, double* a) noexcept
    {
        for (int k = 0; k < kWin; ++k)
            win[(size_t) k] = buf[ix (endExclusive - kWin + k)] * hann[(size_t) k];
        return levinson (win.data(), kWin, a, snap);
    }

    void updateVoicing (long long i) noexcept
    {
        const int nd = 512;
        for (int k = 0; k < nd; ++k)
        {
            double s = 0.0;
            const long long base = i - (long long) (nd - k) * dec;
            for (int j = 0; j < dec; ++j)
                s += raw[ix (base + j)];
            decBuf[(size_t) k] = s / dec;
        }
        double mean = 0.0;
        for (double v : decBuf)
            mean += v;
        mean /= nd;
        double r0 = 0.0;
        for (auto& v : decBuf)
        {
            v -= mean;
            r0 += v * v;
        }
        voicedStrength = 0.0;
        if (r0 > 1.0e-8 * nd)
        {
            const double fd = fs / dec;
            const int lo = std::max (2, (int) (fd / 400.0)), hi = std::min (nd / 2, (int) (fd / 80.0));
            for (int l = lo; l <= hi; ++l)
            {
                double s = 0.0;
                for (int k = 0; k + l < nd; ++k)
                    s += decBuf[(size_t) k] * decBuf[(size_t) (k + l)];
                voicedStrength = std::max (voicedStrength, s / r0);
            }
        }
    }

    static constexpr int lowOrder() noexcept { return tune::kLowOrder; }

    // Amplitude limit of a low-threshold repair: never above 1 dB over the local input peak, and where the region is
    // surrounded by damage (pieces of a long stretch) not above 1.5 times the already repaired signal before it.
    // Above 12 dB the repair is left exactly as it always was.
    double localPeak (long long rs, long long re, long long head, bool active) const noexcept
    {
        if (! active)
            return 1.0e9;
        double m = 1.0e-6, left = 1.0e-6;
        for (long long j = rs - 32; j <= std::min (re + 32, head); ++j)
            m = std::max (m, (double) std::abs (raw[ix (j)]));
        if (lastChain == 0)
            return 1.122 * m;
        for (long long j = rs - 64; j < rs; ++j)
            left = std::max (left, std::abs (buf[ix (j)]));
        return std::min (1.122 * m, std::max (1.5 * left, 0.5 * m));
    }

    void linearRepair (long long rs, long long re, double blend, long long head, bool soft) noexcept
    {
        ++nLinear;
        if (soft)
            blend *= 0.5; // long stretch without usable context: do not invent sound
        const int nu = (int) (re - rs + 1);
        const double a = buf[ix (rs - 1)], b = buf[ix (re + 1)];
        const double lim = localPeak (rs, re, head, soft);
        for (int j = 0; j < nu; ++j)
        {
            const double target = a + (b - a) * (j + 1) / (nu + 1);
            double& v = buf[ix (rs + j)];
            v += blend * (target - v);
            v = std::max (-lim, std::min (lim, v));
        }
    }

    void arRepair (long long rs, long long re, long long head, double blend, bool fast = false) noexcept
    {
        reuseLpc = fast;
        const int nu = (int) (re - rs + 1);
        if (nu < 1)
            return;
        const bool cached = fast && rs >= lpcEnd && rs - lpcEnd <= kLpcReuse;
        const double cost = 2.0 * nu * (kOrder + 1) * (kOrder + 1) + (cached ? 0.0 : 2.0 * kWin * kOrder);
        double a[kOrder];
        if (nu > kMaxLs || budget < cost || ! lpcFrom (rs, a))
        {
            linearRepair (rs, re, blend, head, fast);
            return;
        }
        budget -= cost;
        ++nAr;
        // Short repairs at low thresholds use a lower prediction order (less over-fitting of the 512-sample window).
        const int p = ! fast ? kOrder : lowOrder();
        const double* ap = p == kLow1 ? snap[0] : p == kLow2 ? snap[1] : a;
        double c[kOrder + 1];
        c[0] = 1.0;
        for (int k = 1; k <= p; ++k)
            c[k] = -ap[k - 1];
        const long long mmax = std::min (re + p, head);
        const int nm = (int) (mmax - rs + 1);
        // rk[m]: known part of the prediction error at m = rs..mmax (unknown samples taken as zero).
        double rk[kMaxLs + kOrder + 2];
        double ctxMax = 1.0e-9;
        for (int m = 0; m < nm; ++m)
        {
            double s = 0.0;
            for (int k = 0; k <= p; ++k)
            {
                const long long j = rs + m - k;
                if (j >= rs && j <= re)
                    continue;
                s += c[k] * buf[ix (j)];
            }
            rk[m] = s;
        }
        for (long long j = rs - p; j <= mmax; ++j)
            if (j < rs || j > re)
                ctxMax = std::max (ctxMax, std::abs (buf[ix (j)]));
        double rhs[kMaxLs], sol[kMaxLs];
        for (int i = 0; i < nu; ++i)
        {
            double s = 0.0;
            for (int m = i; m <= std::min (i + p, nm - 1); ++m)
                s += c[m - i] * rk[m];
            rhs[i] = -s;
        }
        // Normal matrix (lower band) and banded Cholesky.
        for (int i = 0; i < nu; ++i)
            for (int j = std::max (0, i - p); j <= i; ++j)
            {
                double s = 0.0;
                const int mHi = std::min (std::min (j + p, nm - 1), nm - 1);
                for (int m = i; m <= mHi; ++m)
                    s += c[m - i] * c[m - j];
                mat[(size_t) (i * nu + j)] = s;
            }
        bool ok = true;
        for (int i = 0; i < nu && ok; ++i)
            for (int j = std::max (0, i - p); j <= i; ++j)
            {
                double s = mat[(size_t) (i * nu + j)];
                if (i == j)
                    s *= (1.0 + 1.0e-9);
                for (int k = std::max (0, i - p); k < j; ++k)
                    if (j - k <= p)
                        s -= mat[(size_t) (i * nu + k)] * mat[(size_t) (j * nu + k)];
                if (i == j)
                {
                    if (s <= 1.0e-12)
                    {
                        ok = false;
                        break;
                    }
                    mat[(size_t) (i * nu + i)] = std::sqrt (s);
                }
                else
                    mat[(size_t) (i * nu + j)] = s / mat[(size_t) (j * nu + j)];
            }
        if (! ok)
        {
            linearRepair (rs, re, blend, head, fast);
            return;
        }
        for (int i = 0; i < nu; ++i)
        {
            double s = rhs[i];
            for (int k = std::max (0, i - p); k < i; ++k)
                s -= mat[(size_t) (i * nu + k)] * sol[k];
            sol[i] = s / mat[(size_t) (i * nu + i)];
        }
        for (int i = nu - 1; i >= 0; --i)
        {
            double s = sol[i];
            for (int k = i + 1; k < nu && k <= i + p; ++k)
                s -= mat[(size_t) (k * nu + i)] * sol[k];
            sol[i] = s / mat[(size_t) (i * nu + i)];
        }
        for (int i = 0; i < nu; ++i)
            if (! std::isfinite (sol[i]) || std::abs (sol[i]) > 8.0 * ctxMax + 0.01)
            {
                --nAr;
                linearRepair (rs, re, blend, head, fast);
                return;
            }
        const double lim = localPeak (rs, re, head, fast);
        for (int i = 0; i < nu; ++i)
        {
            double& v = buf[ix (rs + i)];
            v += blend * (sol[i] - v);
            v = std::max (-lim, std::min (lim, v));
        }
    }

    void popRepair (long long start, long long last) noexcept
    {
        const long long rs = start - popMargin, re = last + popMargin;
        const int nu = (int) (re - rs + 1);
        // Time-aligned low band: the causal low-pass delays low frequencies by popDelay samples.
        const double a = lbRing[ix (rs - 1 + popDelay)], b = lbRing[ix (re + 1 + popDelay)];
        for (int j = 0; j < nu; ++j)
        {
            const double target = a + (b - a) * (j + 1) / (nu + 1);
            buf[ix (rs + j)] += target - (double) lbRing[ix (rs + j + popDelay)];
        }
    }

    void detect (long long i, double x, double lb, const EngineParams& P) noexcept
    {
        if (++hopCnt >= 128)
        {
            hopCnt = 0;
            lpcFromUncached (i - 256, aDet);
            std::copy (&snap[0][0], &snap[0][0] + 2 * kOrder, &aDetLow[0][0]);
        }
        if (++perCnt >= 512)
        {
            perCnt = 0;
            updateVoicing (i);
            voiced = voicedStrength > (double) P.voiceThr;
        }
        budget = std::min (budget + 1500.0, 3.0e6);

        double pred = 0.0;
        const bool lowMode = P.master && ((P.clickOn && effectiveThreshold ((double) P.clickThrDb) < 12.0)
                                          || (P.crackleOn && effectiveThreshold ((double) P.crackleThrDb) < 12.0));
        const int po = lowMode ? lowOrder() : kOrder;
        const double* ad = ! lowMode ? aDet : po == kLow1 ? aDetLow[0] : po == kLow2 ? aDetLow[1] : aDet;
        for (int k = 1; k <= po; ++k)
            pred += ad[k - 1] * (double) raw[ix (i - k)];
        double e = x - pred;
        const bool band = P.lowFreq > 25.0f || P.highFreq < 19500.0f;
        if (band)
        {
            const double gl = 1.0 - std::exp (-2.0 * dsp::kPi * std::min ((double) P.highFreq, 0.45 * fs) / fs);
            const double gh = 1.0 - std::exp (-2.0 * dsp::kPi * (double) P.lowFreq / fs);
            lpState += gl * (e - lpState);
            hpState += gh * (lpState - hpState);
            e = lpState - hpState;
        }
        const double ae = std::abs (e);
        const double sg = std::max (sigma, kFloor);
        const double boost = (P.dialogue && voiced) ? 2.0 : 1.0;
        long long s = 0, en = 0;
        auto& col = pend[(size_t) ((i / colLen) & pendMask)];
        // graph level: peak of residual over its running mean in this column (linear ratio, converted when published)
        col.clickLevel = std::max (col.clickLevel, (float) (ae / sg));
        auto mark = [&] (std::uint16_t Column::*count, long long start) {
            const long long cs = std::max ({ start / colLen, i / colLen - (long long) pendMask + 1, pubCol });
            auto& c = pend[(size_t) (cs & pendMask)];
            if (c.*count < 65535)
                ++(c.*count);
        };

        aeRing[ix (i)] = (float) ae;
        const double boostDb = boost > 1.0 ? 6.0206 : 0.0;

        // on / off thresholds (linear, absolute) for a knob value; off keeps hysteresis and, below 12 dB or above
        // 50 % sensitivity, a relaxed floor so that Sensitivity keeps widening the repairs at every threshold.
        auto thresholds = [&] (float thrDb, float sens, double& on, double& off, bool& split, int& gap) {
            const double eff = effectiveThreshold ((double) thrDb);
            split = eff < 12.0;
            const double depth = std::min (1.0, std::max (0.0, (12.0 - eff) / tune::kDepthDb)); // 0 at 12 dB, 1 well below
            gap = (int) std::lround (kGap - (kGap - tune::kGapSplit) * depth);
            on = dsp::dbToGain (eff) * boost * sg;
            const double ratio = 0.7 + tune::kRatioUp * depth - 0.4 * (double) sens;
            off = std::min (on, std::max (on * ratio, offFloor (eff + boostDb, (double) sens, tune::kQMin) * sg));
        };

        if (P.clickOn)
        {
            double on, off;
            bool split;
            int gap;
            thresholds (P.clickThrDb, P.clickSens, on, off, split, gap);
            const int lm = std::max (2, (int) std::lround ((0.0001 + 0.0049 * (double) P.shape) * fs));
            const int lmax = split ? std::max (8, std::min (lm, kMaxLs - 12)) : lm;
            if (step (clickT, i, ae, on, off, lmax, split, gap, s, en))
            {
                arRepair (s - 2, en + 1, i, 1.0, split);
                for (long long j = s - 2; j <= en + 1; ++j)
                    done[ix (j)] = 1;
                mark (&Column::clickCount, s - 2);
            }
        }
        else
            clickT = {};
        if (P.crackleOn)
        {
            double on, off;
            bool split;
            int gap;
            thresholds (P.crackleThrDb, P.crackleSens, on, off, split, gap);
            split = split && ! P.clickOn; // with click on, longer defects belong to click
            if (step (crackleT, i, ae, on, off, crackleMax, split, gap, s, en))
            {
                int covered = 0;
                if (P.clickOn)
                    for (long long j = s - 2; j <= en + 1; ++j)
                        covered += done[ix (j)];
                if (2 * covered < (int) (en - s + 4)) // not already taken by click
                {
                    arRepair (s - 2, en + 1, i, (double) P.reduction, split);
                    mark (&Column::crackleCount, s - 2);
                }
            }
        }
        else
            crackleT = {};
        {
            const double alb = std::abs (lb);
            const double mean = std::max (popMean, 1.0e-4);
            col.popLevel = std::max (col.popLevel, (float) (alb / mean));
            if (P.popOn)
            {
                const double eff = effectivePopThreshold ((double) P.popThrDb);
                const double on = dsp::dbToGain (eff) * boost * mean;
                const double ratio = 0.7 - 0.4 * (double) P.popSens;
                const double off = std::min (
                    on, std::max (on * ratio, offFloor (eff + boostDb, (double) P.popSens, tune::kPopQMin) * mean));
                const int lmax = (int) std::lround (0.03 * fs);
                if (stepPop (popT, i - popDelay, alb, on, off, lmax, s, en))
                {
                    popRepair (s, en);
                    mark (&Column::popCount, s);
                }
            }
            else
                popT = {};
            // Cumulative mean during the first two seconds so the level estimate bootstraps quickly.
            const double aw = (i < (long long) (2.0 * fs)) ? 1.0 / (double) (i + 1) : 0.0;
            popMean += std::max (aw, (alb < 3.0 * mean) ? aPopFast : aPopSlow) * (alb - popMean);
        }

        const double aa = (ae < 6.0 * sg) ? (ae > sigma ? aUp : aDown) : aSlow;
        sigma += aa * (ae - sigma);
    }

    // Pop tracker: same logic as step() with a longer hold (3 ms); time index is the delay-aligned one.
    bool stepPop (Tracker& t, long long i, double ae, double thrOn, double thrOff, int lmax, long long& s,
                  long long& e) const noexcept
    {
        const int hold = std::max (kGap, (int) std::lround (0.003 * fs));
        if (! t.active)
        {
            if (ae > thrOn && ! t.blocked)
            {
                t.active = true;
                t.start = t.last = i;
            }
            else if (ae < thrOff)
                t.blocked = false;
            return false;
        }
        if (ae > thrOff)
            t.last = i;
        if (t.last - t.start + 1 > lmax)
        {
            t.active = false;
            t.blocked = true;
            return false;
        }
        if (i - t.last >= hold)
        {
            t.active = false;
            s = t.start;
            e = t.last;
            return true;
        }
        return false;
    }

    double fs = 44100.0;
    int latency = 0, ring = 0, mask = 0, dec = 1, crackleMax = 8, popMargin = 4, popDelay = 80, hopCnt = 0, perCnt = 0;
    long long n = 0;
    std::vector<double> buf, mat, hann, win, decBuf;
    std::vector<float> raw, lbRing;
    dsp::Biquad lp;
    double aDet[kOrder] = {};
    double sigma = 0.0, popMean = 0.0, aUp = 0, aDown = 0, aSlow = 0, aPopFast = 0, aPopSlow = 0, hpState = 0,
           lpState = 0, budget = 3.0e6, voicedStrength = 0.0;
    bool voiced = false;
    float removedPeak = 0.0f;
    int colLen = 220, pendMask = 7;
    long long pubCol = 0, qw = 0, qr = 0;
    std::vector<Column> pend, queue;
    float inMin = 0, inMax = 0, outMin = 0, outMax = 0, remPk = 0;
    Tracker clickT, crackleT, popT;
    std::vector<float> aeRing;
    std::vector<std::uint8_t> done;
    double aDetLow[2][kOrder] = {}, aCache[kOrder] = {}, snap[2][kOrder] = {}, snapCache[2][kOrder] = {};
    long long lpcEnd = -1000000, nLinear = 0, nAr = 0;
    bool lpcOk = false, reuseLpc = false;
    int lastChain = 0; // pieces already cut from the stretch the region being repaired belongs to
};
} // namespace ofx::clickreducer
