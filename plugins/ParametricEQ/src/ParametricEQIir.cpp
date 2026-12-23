#include "ParametricEQIir.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::parametriceq
{
void IirEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& b : bands)
    {
        b = Band {};
        for (auto& e : b.env)
            e.prepare (fs);
    }
}

void IirEngine::resetBand (Band& b) const noexcept
{
    b.init = false;
    b.mix = 0.0;
    for (auto& ch : b.st)
        for (auto& t : ch)
            t = {};
    for (auto& d : b.detZ)
        d[0] = d[1] = 0.0;
    for (auto& e : b.env)
        e.reset();
    b.detType = -1;
    b.envAttack = b.envRelease = -1.0f;
}

void IirEngine::reset() noexcept
{
    for (auto& b : bands)
        resetBand (b);
}

void IirEngine::process (double* x0, double* x1, int n, const Snapshot& s, bool mono, DesignMode mode) noexcept
{
    double* x[2] = { x0, x1 };
    const double sm = 1.0 - std::exp (-n / (fs * 0.012));
    const double mixStep = n / (fs * 0.008);
    const double scale = s.g.gainScale;
    bool inMs = false;

    auto toMs = [&]
    {
        for (int i = 0; i < n; ++i)
        {
            const double l = x0[i], r = x1[i];
            x0[i] = 0.5 * (l + r);
            x1[i] = 0.5 * (l - r);
        }
    };
    auto toLr = [&]
    {
        for (int i = 0; i < n; ++i)
        {
            const double m = x0[i], sd = x1[i];
            x0[i] = m + sd;
            x1[i] = m - sd;
        }
    };

    for (int k = 0; k < kNumBands; ++k)
    {
        const BandParams& bp = s.b[k];
        Band& b = bands[k];
        const bool placeOk = ! mono || bp.place == kStereo || bp.place == kMid;
        const bool wantOn = bp.on && placeOk;
        if (! wantOn && b.mix <= 0.0)
        {
            if (b.init)
                resetBand (b);
            continue;
        }

        const bool dyn = bp.dyn && typeSupportsDynamics (bp.type);
        const bool hasGain = typeHasGain (bp.type);
        const double tg = hasGain ? scaledGainDb (bp.gain, scale) : 0.0;
        const double tr = hasGain ? scaledGainDb (bp.range, scale) : 0.0;
        const double tf = std::log (std::clamp ((double) bp.freq, 1.0, 0.49 * fs));
        const double tq = std::log (std::max ((double) bp.q, 0.02));

        // ---- (re)start or smooth the parameters
        bool redesign = false;
        if (! b.init || b.type != bp.type || b.slope != bp.slope || b.mode != mode || b.place != bp.place)
        {
            for (auto& ch : b.st)
                for (auto& t : ch)
                    t = {};
            for (auto& d : b.detZ)
                d[0] = d[1] = 0.0;
            b.logF = tf;
            b.gain = tg;
            b.logQ = tq;
            b.type = bp.type;
            b.slope = bp.slope;
            b.mode = mode;
            b.place = bp.place;
            if (! b.init)
                b.mix = 0.0; // fade in
            b.init = true;
            redesign = true;
        }
        else
        {
            auto follow = [sm] (double& v, double target, double eps)
            {
                const double d = target - v;
                if (d == 0.0)
                    return false;
                v = std::abs (d) < eps ? target : v + sm * d;
                return true;
            };
            redesign |= follow (b.logF, tf, 2.0e-6);
            redesign |= follow (b.logQ, tq, 2.0e-6);
            if (! dyn)
                redesign |= follow (b.gain, tg, 2.0e-4);
        }

        // a bell / shelf with no gain does nothing: skip it (and keep its state clean)
        if (hasGain && ! dyn && std::abs (b.gain) < 0.003 && std::abs (tg) < 0.003)
        {
            resetBand (b);
            continue;
        }

        // ---- signal domain and channels of this band
        const bool needMs = ! mono && (bp.place == kMid || bp.place == kSide);
        const bool needLr = ! mono && (bp.place == kLeft || bp.place == kRight);
        if (needMs && ! inMs)
        {
            toMs();
            inMs = true;
        }
        else if (needLr && inMs)
        {
            toLr();
            inMs = false;
        }
        int mask = 3;
        if (mono)
            mask = 1;
        else if (bp.place == kLeft || bp.place == kMid)
            mask = 1;
        else if (bp.place == kRight || bp.place == kSide)
            mask = 2;

        // ---- dynamics: follow the band level, move the gain
        if (dyn)
        {
            const int dt = bp.type == kBell ? 0 : bp.type == kLowShelf ? 1 : 2;
            const double f = std::exp (b.logF);
            const double qd = dt == 0 ? std::clamp (std::exp (b.logQ), 0.5, 20.0) : 0.70710678;
            if (b.detType != dt || std::abs (f - b.detFreq) > 1.0e-6 * f || std::abs (qd - b.detQ) > 1.0e-6)
            {
                BandSpec ds;
                ds.type = dt == 0 ? kBandPass : dt == 1 ? kHighCut : kLowCut;
                ds.freq = f;
                ds.q = qd;
                ds.slope = 1;
                SectionSet tmp;
                designBand (ds, fs, DesignMode::Bilinear, tmp);
                b.det = tmp.c[0];
                b.detType = dt;
                b.detFreq = f;
                b.detQ = qd;
            }
            if (b.envAttack != bp.attack || b.envRelease != bp.release)
            {
                for (auto& e : b.env)
                {
                    e.setAttackMs (bp.attack);
                    e.setReleaseMs (bp.release);
                }
                b.envAttack = bp.attack;
                b.envRelease = bp.release;
            }
            double level = -200.0;
            for (int c = 0; c < 2; ++c)
            {
                if (! (mask & (1 << c)))
                    continue;
                double last = 0.0;
                double* z = b.detZ[c];
                const double* in = x[c];
                for (int i = 0; i < n; ++i)
                {
                    const double v = in[i];
                    const double d = b.det.b0 * v + z[0];
                    z[0] = b.det.b1 * v - b.det.a1 * d + z[1];
                    z[1] = b.det.b2 * v - b.det.a2 * d;
                    last = b.env[c].process (d);
                }
                level = std::max (level, dsp::gainToDb (last));
            }
            const double amount = std::clamp ((level - (double) bp.thr) / 10.0, 0.0, 1.0);
            b.gain = tg + (tr - tg) * amount;
            redesign = true;
        }

        if (redesign)
        {
            BandSpec sp;
            sp.type = bp.type;
            sp.freq = std::exp (b.logF);
            sp.gainDb = b.gain;
            sp.q = std::exp (b.logQ);
            sp.slope = bp.slope;
            designBand (sp, fs, mode, b.set);
        }

        // ---- filter
        const double target = wantOn ? 1.0 : 0.0;
        const double m0 = b.mix;
        const double m1 = m0 < target ? std::min (target, m0 + mixStep) : std::max (target, m0 - mixStep);
        b.mix = m1;
        const int ns = b.set.count;
        const bool steady = m0 == 1.0 && m1 == 1.0;

        for (int c = 0; c < 2; ++c)
        {
            if (! (mask & (1 << c)))
                continue;
            double* d = x[c];
            Tdf* st = b.st[c];
            for (int i = 0; i < n; ++i)
            {
                const double v0 = d[i];
                double v = v0;
                for (int j = 0; j < ns; ++j)
                {
                    const auto& co = b.set.c[j];
                    const double y = co.b0 * v + st[j].z1;
                    st[j].z1 = co.b1 * v - co.a1 * y + st[j].z2;
                    st[j].z2 = co.b2 * v - co.a2 * y;
                    v = y;
                }
                if (steady)
                    d[i] = v;
                else
                {
                    const double m = m0 + (m1 - m0) * (double) (i + 1) / (double) n;
                    d[i] = v0 + m * (v - v0);
                }
            }
        }

        if (! std::isfinite (x[0][n - 1]) || ! std::isfinite (x[1][n - 1]) || std::abs (x[0][n - 1]) > 1.0e9
            || std::abs (x[1][n - 1]) > 1.0e9)
        {
            resetBand (b);
            for (int i = 0; i < n; ++i)
                x0[i] = x1[i] = 0.0;
        }
    }

    if (inMs)
        toLr();
}
} // namespace ofx::parametriceq
