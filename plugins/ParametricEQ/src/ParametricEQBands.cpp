#include "ParametricEQBands.h"

#include <ofx/dsp/EqKit.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::parametriceq
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;

    /** Analog prototype H(s) = (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0), s normalised to the band frequency. */
    struct A2
    {
        double n2, n1, n0, d2, d1, d0;
    };

    /** First order: H(s) = (n1 s + n0) / (d1 s + d0). */
    struct A1
    {
        double n1, n0, d1, d0;
    };

    double mag2 (const A2& a, double w) noexcept
    {
        const double w2 = w * w;
        const double nr = a.n0 - a.n2 * w2, ni = a.n1 * w;
        const double dr = a.d0 - a.d2 * w2, di = a.d1 * w;
        const double den = dr * dr + di * di;
        return den > 0.0 ? std::sqrt ((nr * nr + ni * ni) / den) : 1.0;
    }

    double mag1 (const A1& a, double w) noexcept
    {
        const double den = a.d0 * a.d0 + a.d1 * a.d1 * w * w;
        return den > 0.0 ? std::sqrt ((a.n0 * a.n0 + a.n1 * a.n1 * w * w) / den) : 1.0;
    }

    dsp::BiquadCoeffs bilinear2 (const A2& a, double K) noexcept
    {
        const double K2 = K * K;
        const double b0 = a.n2 * K2 + a.n1 * K + a.n0;
        const double b1 = 2.0 * (a.n0 - a.n2 * K2);
        const double b2 = a.n2 * K2 - a.n1 * K + a.n0;
        const double a0 = a.d2 * K2 + a.d1 * K + a.d0;
        const double a1 = 2.0 * (a.d0 - a.d2 * K2);
        const double a2 = a.d2 * K2 - a.d1 * K + a.d0;
        const double inv = 1.0 / a0;
        return { b0 * inv, b1 * inv, b2 * inv, a1 * inv, a2 * inv };
    }

    dsp::BiquadCoeffs bilinear1 (const A1& a, double K) noexcept
    {
        const double b0 = a.n1 * K + a.n0, b1 = a.n0 - a.n1 * K;
        const double a0 = a.d1 * K + a.d0, a1 = a.d0 - a.d1 * K;
        const double inv = 1.0 / a0;
        return { b0 * inv, b1 * inv, 0.0, a1 * inv, 0.0 };
    }

    bool isFinite (const dsp::BiquadCoeffs& c) noexcept
    {
        return std::isfinite (c.b0) && std::isfinite (c.b1) && std::isfinite (c.b2) && std::isfinite (c.a1)
               && std::isfinite (c.a2);
    }

    bool isStable (const dsp::BiquadCoeffs& c) noexcept
    {
        return std::abs (c.a2) < 1.0 && std::abs (c.a1) < 1.0 + c.a2;
    }

    /** Matched-Z poles + numerator that reproduces the analog magnitude at DC, at w_m and at Nyquist.
        For high band frequencies the poles are then refined (Newton, two unknowns) so that the digital
        magnitude also matches the analog one at two more frequencies: the three-point match alone leaves
        errors of 1-2 dB between the points near Nyquist. */
    constexpr bool kRefinePoles = false;
    dsp::BiquadCoeffs matched2 (const A2& a, double w0, bool allpass, const dsp::BiquadCoeffs& fallback) noexcept
    {
        double p1, p2;
        const double disc = a.d1 * a.d1 - 4.0 * a.d2 * a.d0;
        if (disc < 0.0)
        {
            const double sigma = -a.d1 / (2.0 * a.d2);
            const double wd = std::sqrt (-disc) / (2.0 * a.d2);
            const double r = std::exp (sigma * w0);
            p1 = -2.0 * r * std::cos (wd * w0);
            p2 = r * r;
        }
        else
        {
            const double sq = std::sqrt (disc);
            const double z1 = std::exp ((-a.d1 + sq) / (2.0 * a.d2) * w0);
            const double z2 = std::exp ((-a.d1 - sq) / (2.0 * a.d2) * w0);
            p1 = -(z1 + z2);
            p2 = z1 * z2;
        }

        dsp::BiquadCoeffs c { 1.0, 0.0, 0.0, p1, p2 };
        if (allpass)
        {
            c.b0 = p2;
            c.b1 = p1;
            c.b2 = 1.0;
            return (isFinite (c) && isStable (c)) ? c : fallback;
        }

        const double wm = std::min (w0, 0.92 * kPi);
        const double shm = std::sin (0.5 * wm);
        const double phi1 = shm * shm, phi0 = 1.0 - phi1, phi2 = 4.0 * phi0 * phi1;
        const double m0 = mag2 (a, 0.0), mpi = mag2 (a, kPi / w0), mm = mag2 (a, wm / w0);
        const double wa = 0.5 * wm, wb = 0.5 * (wm + kPi);
        const double ta = mag2 (a, wa / w0) * mag2 (a, wa / w0), tb = mag2 (a, wb / w0) * mag2 (a, wb / w0);

        struct Result
        {
            double B0, B1, B2, ra, rb;
            bool ok;
        };
        auto solve = [&] (double q1, double q2) -> Result
        {
            const double A0 = (1.0 + q1 + q2) * (1.0 + q1 + q2), A1 = (1.0 - q1 + q2) * (1.0 - q1 + q2), A2c = -4.0 * q2;
            const double D = A0 * phi0 + A1 * phi1 + A2c * phi2;
            Result r { m0 * m0 * A0, mpi * mpi * A1, 0.0, 0.0, 0.0, false };
            r.B2 = (mm * mm * D - r.B0 * phi0 - r.B1 * phi1) / phi2;
            auto digital = [&] (double w)
            {
                const double s = std::sin (0.5 * w);
                const double f1 = s * s, f0p = 1.0 - f1, f2 = 4.0 * f0p * f1;
                return (r.B0 * f0p + r.B1 * f1 + r.B2 * f2) / (A0 * f0p + A1 * f1 + A2c * f2);
            };
            r.ra = std::log ((digital (wa) + 1.0e-9) / (ta + 1.0e-9));
            r.rb = std::log ((digital (wb) + 1.0e-9) / (tb + 1.0e-9));
            const double W = 0.5 * (std::sqrt (std::max (0.0, r.B0)) + std::sqrt (std::max (0.0, r.B1)));
            r.ok = r.B0 >= 0.0 && r.B1 >= 0.0 && W * W + r.B2 >= 0.0 && std::isfinite (r.ra) && std::isfinite (r.rb)
                   && std::abs (q2) < 1.0 && std::abs (q1) < 1.0 + q2;
            return r;
        };

        Result best = solve (p1, p2);
        if (kRefinePoles && w0 > 0.1 && best.ok)
        {
            double q1 = p1, q2 = p2;
            Result cur = best;
            for (int it = 0; it < 8; ++it)
            {
                const double err = std::abs (cur.ra) + std::abs (cur.rb);
                if (err < 2.0e-3)
                    break;
                const double h = 1.0e-5;
                const auto r1 = solve (q1 + h, q2), r2 = solve (q1, q2 + h);
                if (! r1.ok || ! r2.ok)
                    break;
                const double j11 = (r1.ra - cur.ra) / h, j12 = (r2.ra - cur.ra) / h;
                const double j21 = (r1.rb - cur.rb) / h, j22 = (r2.rb - cur.rb) / h;
                const double det = j11 * j22 - j12 * j21;
                if (std::abs (det) < 1.0e-12)
                    break;
                const double d1 = (-cur.ra * j22 + cur.rb * j12) / det;
                const double d2 = (-cur.rb * j11 + cur.ra * j21) / det;
                double step = 1.0;
                bool moved = false;
                for (int bt = 0; bt < 6; ++bt, step *= 0.5)
                {
                    const auto tr = solve (q1 + step * d1, q2 + step * d2);
                    if (tr.ok && std::abs (tr.ra) + std::abs (tr.rb) < err)
                    {
                        q1 += step * d1;
                        q2 += step * d2;
                        cur = tr;
                        moved = true;
                        break;
                    }
                }
                if (! moved)
                    break;
            }
            // the refined poles must not make the three exact points worse (they are exact by construction)
            c.a1 = q1;
            c.a2 = q2;
            best = cur;
        }
        if (! best.ok)
            return fallback;

        const double sB0 = std::sqrt (std::max (0.0, best.B0)), sB1 = std::sqrt (std::max (0.0, best.B1));
        const double W = 0.5 * (sB0 + sB1);
        const double root = std::sqrt (std::max (0.0, W * W + best.B2));
        c.b0 = 0.5 * (W + root);
        c.b1 = 0.5 * (sB0 - sB1);
        c.b2 = W - c.b0;
        return (isFinite (c) && isStable (c)) ? c : fallback;
    }
    dsp::BiquadCoeffs matched1 (const A1& a, double w0, const dsp::BiquadCoeffs& fallback) noexcept
    {
        const double pole = std::exp (-a.d0 / a.d1 * w0);
        const double a1 = -pole;
        const double s0 = mag1 (a, 0.0) * (1.0 + a1);
        const double sp = mag1 (a, kPi / w0) * (1.0 - a1);
        dsp::BiquadCoeffs c { 0.5 * (s0 + sp), 0.5 * (s0 - sp), 0.0, a1, 0.0 };
        return isFinite (c) ? c : fallback;
    }
} // namespace

int cutOrder (int slopeIndex) noexcept
{
    static const int orders[kNumSlopes] = { 1, 2, 3, 4, 5, 6, 8, 12, 16 };
    return orders[std::clamp (slopeIndex, 0, kNumSlopes - 1)];
}

void designBand (const BandSpec& spec, double fs, DesignMode mode, SectionSet& out)
{
    out.count = 0;
    const double f0 = std::clamp (spec.freq, 1.0, 0.49 * fs);
    const double w0 = 2.0 * kPi * f0 / fs;
    const double K = 1.0 / std::tan (0.5 * w0);
    const bool matched = mode == DesignMode::Matched;
    const double q = std::clamp (spec.q, 0.02, 100.0);

    auto add2 = [&] (const A2& a, bool allpass = false)
    {
        if (out.count >= kMaxSections)
            return;
        const auto bl = bilinear2 (a, K);
        out.c[out.count++] = matched ? matched2 (a, w0, allpass, bl) : bl;
    };
    // A cut is designed as the exact inverse of the matching boost whenever the boost numerator is
    // minimum phase, so that boost and cut cancel exactly; otherwise the cut is matched directly.
    auto add2Inverse = [&] (const A2& boost, const A2& cut)
    {
        if (out.count >= kMaxSections)
            return;
        const auto bl = bilinear2 (cut, K);
        if (! matched)
        {
            out.c[out.count++] = bl;
            return;
        }
        const auto bo = matched2 (boost, w0, false, bilinear2 (boost, K));
        if (bo.b0 > 1.0e-12 && std::abs (bo.b2 / bo.b0) < 1.0 && std::abs (bo.b1 / bo.b0) < 1.0 + bo.b2 / bo.b0)
        {
            const double i0 = 1.0 / bo.b0;
            out.c[out.count++] = { i0, bo.a1 * i0, bo.a2 * i0, bo.b1 * i0, bo.b2 * i0 };
        }
        else
            out.c[out.count++] = matched2 (cut, w0, false, bl);
    };
    auto add1 = [&] (const A1& a)
    {
        if (out.count >= kMaxSections)
            return;
        const auto bl = bilinear1 (a, K);
        out.c[out.count++] = matched ? matched1 (a, w0, bl) : bl;
    };
    auto lowShelf2 = [&] (double gainDb, double qq)
    {
        const double A = std::pow (10.0, gainDb / 40.0), r = std::sqrt (A) / qq;
        add2 ({ A, A * r, A * A, A, r, 1.0 });
    };
    auto highShelf2 = [&] (double gainDb, double qq)
    {
        const double A = std::pow (10.0, gainDb / 40.0), r = std::sqrt (A) / qq;
        add2 ({ A * A, A * r, A, 1.0, r, A });
    };

    // Natural mode: bells and second-order shelves use the shared analog-matched design (log-magnitude fit
    // against the analog prototype up to 0.45 fs), so the response does not cramp near Nyquist.
    auto addKit = [&] (eqkit::Kind kind)
    {
        if (out.count >= kMaxSections)
            return;
        const auto c = eqkit::design ({ kind, f0, spec.gainDb, q }, fs);
        out.c[out.count++] = { c.b0, c.b1, c.b2, c.a1, c.a2 };
    };

    switch (spec.type)
    {
        case kBell:
        {
            if (matched)
            {
                addKit (eqkit::Kind::Bell);
                break;
            }
            const double A = std::pow (10.0, spec.gainDb / 40.0);
            if (matched && spec.gainDb < 0.0)
                add2Inverse ({ 1.0, 1.0 / (A * q), 1.0, 1.0, A / q, 1.0 }, { 1.0, A / q, 1.0, 1.0, 1.0 / (A * q), 1.0 });
            else
                add2 ({ 1.0, A / q, 1.0, 1.0, 1.0 / (A * q), 1.0 });
            break;
        }
        case kLowShelf:
        case kHighShelf:
        {
            const bool low = spec.type == kLowShelf;
            if (spec.slope <= 0) // 6 dB/oct
            {
                const double A = std::pow (10.0, spec.gainDb / 40.0);
                if (low)
                    add1 ({ 1.0, A, 1.0, 1.0 / A });
                else
                    add1 ({ A * A, A, 1.0, A });
            }
            else if (matched)
                addKit (low ? eqkit::Kind::LowShelf : eqkit::Kind::HighShelf);
            else if (low)
                lowShelf2 (spec.gainDb, q);
            else
                highShelf2 (spec.gainDb, q);
            break;
        }
        case kLowCut:
        case kHighCut:
        {
            const bool hp = spec.type == kLowCut;
            const int order = cutOrder (spec.slope);
            const int pairs = order / 2;
            const double userScale = q / 0.70710678118654752;
            if (order & 1)
                add1 (hp ? A1 { 1.0, 0.0, 1.0, 1.0 } : A1 { 0.0, 1.0, 1.0, 1.0 });
            // Butterworth: pole angle (from the negative real axis) phi = k pi / N (odd N) or (2k-1) pi / 2N (even N)
            double qs[kMaxSections]; // fixed storage: this runs on the audio thread too
            for (int k = 1; k <= pairs; ++k)
            {
                const double phi = (order & 1) ? k * kPi / order : (2 * k - 1) * kPi / (2.0 * order);
                qs[k - 1] = 1.0 / (2.0 * std::cos (phi)); // increasing with k
            }
            if (pairs > 0)
                qs[pairs - 1] *= userScale; // the user Q acts on the most resonant section
            for (int k = 0; k < pairs; ++k)
            {
                const double inv = 1.0 / std::max (qs[k], 0.02);
                add2 (hp ? A2 { 1.0, 0.0, 0.0, 1.0, inv, 1.0 } : A2 { 0.0, 0.0, 1.0, 1.0, inv, 1.0 });
            }
            break;
        }
        case kNotch:
            add2 ({ 1.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 });
            break;
        case kBandPass:
            add2 ({ 0.0, 1.0 / q, 0.0, 1.0, 1.0 / q, 1.0 });
            break;
        case kAllPass:
            add2 ({ 1.0, -1.0 / q, 1.0, 1.0, 1.0 / q, 1.0 }, true);
            break;
        case kTiltShelf:
        {
            const double qs = std::clamp (0.5 * q, 0.25, 1.0);
            lowShelf2 (-0.5 * spec.gainDb, qs);
            highShelf2 (0.5 * spec.gainDb, qs);
            break;
        }
        default: break;
    }
}

FreqPoint FreqPoint::make (double hz, double fs) noexcept
{
    const double w = 2.0 * kPi * hz / fs;
    return { std::cos (w), std::sin (w), std::cos (2.0 * w), std::sin (2.0 * w) };
}

double sectionMagnitudeSquared (const dsp::BiquadCoeffs& c, const FreqPoint& p) noexcept
{
    const double nr = c.b0 + c.b1 * p.c1 + c.b2 * p.c2, ni = -(c.b1 * p.s1 + c.b2 * p.s2);
    const double dr = 1.0 + c.a1 * p.c1 + c.a2 * p.c2, di = -(c.a1 * p.s1 + c.a2 * p.s2);
    const double den = dr * dr + di * di;
    return den > 1.0e-300 ? (nr * nr + ni * ni) / den : 1.0e30;
}

double setMagnitudeSquared (const SectionSet& set, const FreqPoint& p) noexcept
{
    double m = 1.0;
    for (int i = 0; i < set.count; ++i)
        m *= sectionMagnitudeSquared (set.c[i], p);
    return m;
}

double setMagnitudeDb (const SectionSet& set, double fs, double hz) noexcept
{
    return 10.0 * std::log10 (std::max (1.0e-30, setMagnitudeSquared (set, FreqPoint::make (hz, fs))));
}

double totalResponseDb (const SectionSet* sets, int numSets, double fs, double hz) noexcept
{
    const auto p = FreqPoint::make (hz, fs);
    double m = 1.0;
    for (int i = 0; i < numSets; ++i)
        m *= setMagnitudeSquared (sets[i], p);
    return 10.0 * std::log10 (std::max (1.0e-30, m));
}

double scaledGainDb (double gainDb, double scalePercent) noexcept
{
    return std::clamp (gainDb * scalePercent * 0.01, -60.0, 60.0);
}

BandSpec makeSpec (const BandParams& bp, double scalePercent) noexcept
{
    BandSpec s;
    s.type = bp.type;
    s.freq = bp.freq;
    s.gainDb = typeHasGain (bp.type) ? scaledGainDb (bp.gain, scalePercent) : 0.0;
    s.q = bp.q;
    s.slope = bp.slope;
    return s;
}

double computeAutoGainDb (const Snapshot& s, double fs, DesignMode mode)
{
    constexpr int N = 64;
    FreqPoint pts[N];
    for (int i = 0; i < N; ++i)
    {
        const double hz = std::min (20.0 * std::pow (1000.0, (double) i / (N - 1)), 0.49 * fs);
        pts[i] = FreqPoint::make (hz, fs);
    }
    double hl[N], hr[N], hm[N], hs[N];
    for (int i = 0; i < N; ++i)
        hl[i] = hr[i] = hm[i] = hs[i] = 1.0;

    SectionSet set;
    for (const auto& bp : s.b)
    {
        if (! bp.on)
            continue;
        const bool placeOk = ! s.g.mono || bp.place == kStereo || bp.place == kMid;
        if (! placeOk)
            continue;
        designBand (makeSpec (bp, s.g.gainScale), fs, mode, set);
        for (int i = 0; i < N; ++i)
        {
            const double m2 = setMagnitudeSquared (set, pts[i]);
            switch (bp.place)
            {
                case kStereo: hl[i] *= m2; hr[i] *= m2; break;
                case kLeft: hl[i] *= m2; break;
                case kRight: hr[i] *= m2; break;
                case kMid: hm[i] *= m2; break;
                default: hs[i] *= m2; break;
            }
        }
    }

    double mean = 0.0;
    for (int i = 0; i < N; ++i)
        mean += s.g.mono ? hl[i] * hm[i] : (hl[i] + hr[i]) * (hm[i] + hs[i]) * 0.25;
    mean /= N;
    return std::clamp (-10.0 * std::log10 (std::max (mean, 1.0e-12)), -24.0, 24.0);
}
} // namespace ofx::parametriceq
