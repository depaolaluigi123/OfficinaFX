// OfficinaFX - small EQ toolkit shared (by copy) between the stepped-EQ plugins. GPLv3.
// Magnitude-matched biquad sections (no cramping near Nyquist), smoothed stages, a level- and
// frequency-dependent saturator (first-order anti-derivative anti-aliasing) and parameter helpers.
#pragma once

#include <ofx/core/ParamHelpers.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::eqkit
{
inline constexpr double kPi = 3.14159265358979323846;

struct Bq
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

enum class Kind
{
    Off, Bell, LowShelf, HighShelf, LowShelf1, HighShelf1,
    LowPass2, HighPass2, LowPass1, HighPass1, BandPass, Notch
};

struct Spec
{
    Kind kind = Kind::Off;
    double freq = 1000.0, gainDb = 0.0, q = 0.70710678118654752;

    bool hasGain() const noexcept
    {
        return kind == Kind::Bell || kind == Kind::LowShelf || kind == Kind::HighShelf || kind == Kind::LowShelf1
               || kind == Kind::HighShelf1;
    }
};

namespace detail
{
    /** Analog prototype (s normalised to the band frequency): (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0). */
    struct A2
    {
        double n2, n1, n0, d2, d1, d0;
    };

    inline double mag2 (const A2& a, double w) noexcept
    {
        const double w2 = w * w;
        const double nr = a.n0 - a.n2 * w2, ni = a.n1 * w, dr = a.d0 - a.d2 * w2, di = a.d1 * w;
        const double den = dr * dr + di * di;
        return den > 0.0 ? std::sqrt ((nr * nr + ni * ni) / den) : 1.0;
    }

    inline Bq bilinear2 (const A2& a, double K) noexcept
    {
        const double K2 = K * K;
        const double b0 = a.n2 * K2 + a.n1 * K + a.n0, b1 = 2.0 * (a.n0 - a.n2 * K2), b2 = a.n2 * K2 - a.n1 * K + a.n0;
        const double a0 = a.d2 * K2 + a.d1 * K + a.d0, a1 = 2.0 * (a.d0 - a.d2 * K2), a2 = a.d2 * K2 - a.d1 * K + a.d0;
        const double inv = 1.0 / a0;
        return { b0 * inv, b1 * inv, b2 * inv, a1 * inv, a2 * inv };
    }

    inline bool finite (const Bq& c) noexcept
    {
        return std::isfinite (c.b0) && std::isfinite (c.b1) && std::isfinite (c.b2) && std::isfinite (c.a1)
               && std::isfinite (c.a2);
    }

    inline bool stable (const Bq& c) noexcept { return std::abs (c.a2) < 1.0 && std::abs (c.a1) < 1.0 + c.a2; }

    /** Matched-Z poles; numerator chosen so that the digital magnitude equals the analog one at DC, at the band
        frequency (clamped to 0.92 pi) and at Nyquist. */
    inline Bq matched2 (const A2& a, double w0, const Bq& fallback) noexcept
    {
        double p1, p2;
        const double disc = a.d1 * a.d1 - 4.0 * a.d2 * a.d0;
        if (disc < 0.0)
        {
            const double sigma = -a.d1 / (2.0 * a.d2), wd = std::sqrt (-disc) / (2.0 * a.d2);
            const double r = std::exp (sigma * w0);
            p1 = -2.0 * r * std::cos (wd * w0);
            p2 = r * r;
        }
        else
        {
            const double sq = std::sqrt (disc);
            const double z1 = std::exp ((-a.d1 + sq) / (2.0 * a.d2) * w0), z2 = std::exp ((-a.d1 - sq) / (2.0 * a.d2) * w0);
            p1 = -(z1 + z2);
            p2 = z1 * z2;
        }
        Bq c { 1.0, 0.0, 0.0, p1, p2 };
        const double wm = std::min (w0, 0.92 * kPi);
        const double shm = std::sin (0.5 * wm);
        const double phi1 = shm * shm, phi0 = 1.0 - phi1, phi2 = 4.0 * phi0 * phi1;
        const double m0 = mag2 (a, 0.0), mpi = mag2 (a, kPi / w0), mm = mag2 (a, wm / w0);
        const double A0 = (1.0 + p1 + p2) * (1.0 + p1 + p2), A1 = (1.0 - p1 + p2) * (1.0 - p1 + p2), A2c = -4.0 * p2;
        const double D = A0 * phi0 + A1 * phi1 + A2c * phi2;
        const double B0 = m0 * m0 * A0, B1 = mpi * mpi * A1;
        const double B2 = (mm * mm * D - B0 * phi0 - B1 * phi1) / phi2;
        const double sB0 = std::sqrt (std::max (0.0, B0)), sB1 = std::sqrt (std::max (0.0, B1));
        const double W = 0.5 * (sB0 + sB1);
        if (B0 < 0.0 || B1 < 0.0 || W * W + B2 < 0.0 || ! stable (c))
            return fallback;
        const double root = std::sqrt (std::max (0.0, W * W + B2));
        c.b0 = 0.5 * (W + root);
        c.b1 = 0.5 * (sB0 - sB1);
        c.b2 = W - c.b0;
        return (finite (c) && stable (c)) ? c : fallback;
    }

    inline A2 prototype (const Spec& s, bool& firstOrder) noexcept
    {
        firstOrder = false;
        const double q = std::clamp (s.q, 0.05, 100.0);
        const double A = std::pow (10.0, s.gainDb / 40.0);
        switch (s.kind)
        {
            case Kind::Bell: return { 1.0, A / q, 1.0, 1.0, 1.0 / (A * q), 1.0 };
            case Kind::LowShelf: { const double r = std::sqrt (A) / q; return { A, A * r, A * A, A, r, 1.0 }; }
            case Kind::HighShelf: { const double r = std::sqrt (A) / q; return { A * A, A * r, A, 1.0, r, A }; }
            case Kind::LowShelf1: firstOrder = true; return { 0.0, 1.0, A, 0.0, 1.0, 1.0 / A };
            case Kind::HighShelf1: firstOrder = true; return { 0.0, A * A, A, 0.0, 1.0, A };
            case Kind::LowPass2: return { 0.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 };
            case Kind::HighPass2: return { 1.0, 0.0, 0.0, 1.0, 1.0 / q, 1.0 };
            case Kind::LowPass1: firstOrder = true; return { 0.0, 0.0, 1.0, 0.0, 1.0, 1.0 };
            case Kind::HighPass1: firstOrder = true; return { 0.0, 1.0, 0.0, 0.0, 1.0, 1.0 };
            case Kind::BandPass: return { 0.0, 1.0 / q, 0.0, 1.0, 1.0 / q, 1.0 };
            case Kind::Notch: return { 1.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 };
            case Kind::Off:
            default: break;
        }
        return { 0.0, 0.0, 1.0, 0.0, 0.0, 1.0 };
    }

    inline Bq bilinear1 (double n1, double n0, double d1, double d0, double K) noexcept
    {
        const double b0 = n1 * K + n0, b1 = n0 - n1 * K, a0 = d1 * K + d0, a1 = d0 - d1 * K;
        const double inv = 1.0 / a0;
        return { b0 * inv, b1 * inv, 0.0, a1 * inv, 0.0 };
    }

    inline Bq matched1 (double n1, double n0, double d1, double d0, double w0, const Bq& fallback) noexcept
    {
        auto mag = [&] (double w) { return std::sqrt ((n0 * n0 + n1 * n1 * w * w) / (d0 * d0 + d1 * d1 * w * w)); };
        const double pole = std::exp (-d0 / d1 * w0), a1 = -pole;
        const double s0 = mag (0.0) * (1.0 + a1), sp = mag (kPi / w0) * (1.0 - a1);
        const Bq c { 0.5 * (s0 + sp), 0.5 * (s0 - sp), 0.0, a1, 0.0 };
        return finite (c) ? c : fallback;
    }
} // namespace detail

/** Remembers the last magnitude fit of a section so that the next (slightly different) design starts from it. */
struct FitMemory
{
    double x[5] = {};
    bool valid = false;
    Kind kind = Kind::Off;
};

namespace detail
{
    inline constexpr int kFitPts = 49;

    /** Frequency grid of the magnitude fit (1 Hz, then 20 Hz up to 0.45 fs) with the trigonometric terms of
        |H|^2 precomputed: |H|^2 = (B0 c0 + B1 c1 + B2 c2) / (A0 c0 + A1 c1 + A2 c2). */
    struct Grid
    {
        double fs = 0.0;
        double f[kFitPts], c0[kFitPts], c1[kFitPts], c2[kFitPts];
    };

    inline const Grid& grid (double fs) noexcept
    {
        thread_local Grid g;
        if (g.fs != fs)
        {
            g.fs = fs;
            for (int k = 0; k < kFitPts; ++k)
            {
                g.f[k] = k == 0 ? 1.0 : 20.0 * std::pow (0.45 * fs / 20.0, (double) (k - 1) / (kFitPts - 2));
                const double sh = std::sin (kPi * g.f[k] / fs);
                g.c1[k] = sh * sh;
                g.c0[k] = 1.0 - g.c1[k];
                g.c2[k] = 4.0 * g.c0[k] * g.c1[k];
            }
        }
        return g;
    }

    inline double fitCost (const double x[5], const Grid& g, const double* tgt, double* res, double (*J)[5]) noexcept
    {
        const double B0 = x[0] * x[0], B1 = x[1] * x[1], B2 = x[2], p1 = x[3], p2 = x[4];
        const double u = 1.0 + p1 + p2, v = 1.0 - p1 + p2;
        const double A0 = u * u, A1 = v * v, A2c = -4.0 * p2;
        double cost = 0.0;
        for (int k = 0; k < kFitPts; ++k)
        {
            const double N = B0 * g.c0[k] + B1 * g.c1[k] + B2 * g.c2[k];
            const double D = std::max (1.0e-300, A0 * g.c0[k] + A1 * g.c1[k] + A2c * g.c2[k]);
            const bool live = N > 1.0e-6 * D;
            const double r = std::log (live ? N / D : 1.0e-6) - tgt[k];
            cost += r * r;
            if (res != nullptr)
                res[k] = r;
            if (J != nullptr)
            {
                if (live)
                {
                    J[k][0] = 2.0 * x[0] * g.c0[k] / N;
                    J[k][1] = 2.0 * x[1] * g.c1[k] / N;
                    J[k][2] = g.c2[k] / N;
                    J[k][3] = -(2.0 * u * g.c0[k] - 2.0 * v * g.c1[k]) / D;
                    J[k][4] = -(2.0 * u * g.c0[k] + 2.0 * v * g.c1[k] - 4.0 * g.c2[k]) / D;
                }
                else
                    for (int j = 0; j < 5; ++j)
                        J[k][j] = 0.0;
            }
        }
        return cost;
    }

    inline bool solve5 (double H[5][5], double b[5], double out[5]) noexcept
    {
        int idx[5] = { 0, 1, 2, 3, 4 };
        for (int c = 0; c < 5; ++c)
        {
            int piv = c;
            for (int r = c + 1; r < 5; ++r)
                if (std::abs (H[r][c]) > std::abs (H[piv][c]))
                    piv = r;
            if (std::abs (H[piv][c]) < 1.0e-30)
                return false;
            if (piv != c)
            {
                for (int k = 0; k < 5; ++k)
                    std::swap (H[c][k], H[piv][k]);
                std::swap (b[c], b[piv]);
            }
            for (int r = c + 1; r < 5; ++r)
            {
                const double f = H[r][c] / H[c][c];
                for (int k = c; k < 5; ++k)
                    H[r][k] -= f * H[c][k];
                b[r] -= f * b[c];
            }
        }
        for (int r = 4; r >= 0; --r)
        {
            double acc = b[r];
            for (int k = r + 1; k < 5; ++k)
                acc -= H[r][k] * out[k];
            out[r] = acc / H[r][r];
        }
        (void) idx;
        return true;
    }

    /** Levenberg-Marquardt on the log magnitude error. x = (sqrt B0, sqrt B1, B2, p1, p2). Returns the final cost. */
    inline double runFit (double x[5], const Grid& g, const double* tgt, int maxIter) noexcept
    {
        double res[kFitPts], J[kFitPts][5];
        double cost = fitCost (x, g, tgt, res, J);
        double lam = 1.0e-3;
        for (int it = 0; it < maxIter && cost > 1.0e-9; ++it)
        {
            double H[5][5] = {}, gr[5] = {};
            for (int k = 0; k < kFitPts; ++k)
                for (int i = 0; i < 5; ++i)
                {
                    gr[i] += J[k][i] * res[k];
                    for (int j = 0; j < 5; ++j)
                        H[i][j] += J[k][i] * J[k][j];
                }
            bool accepted = false;
            for (int attempt = 0; attempt < 10 && ! accepted; ++attempt)
            {
                double Hd[5][5], b[5], dx[5];
                for (int i = 0; i < 5; ++i)
                {
                    b[i] = -gr[i];
                    for (int j = 0; j < 5; ++j)
                        Hd[i][j] = H[i][j];
                    Hd[i][i] += lam * (H[i][i] + 1.0e-9);
                }
                if (solve5 (Hd, b, dx))
                {
                    double xn[5];
                    for (int i = 0; i < 5; ++i)
                        xn[i] = x[i] + dx[i];
                    bool ok = std::isfinite (xn[0]) && std::isfinite (xn[1]) && std::isfinite (xn[2]) && xn[4] < 0.9995
                              && xn[4] > -0.9995 && std::abs (xn[3]) < 1.0 + xn[4] - 1.0e-4;
                    if (ok)
                    {
                        const double W = 0.5 * (std::abs (xn[0]) + std::abs (xn[1]));
                        ok = W * W + xn[2] >= 0.0; // the numerator must have real coefficients
                    }
                    if (ok)
                    {
                        const double c = fitCost (xn, g, tgt, nullptr, nullptr);
                        if (c < cost)
                        {
                            for (int i = 0; i < 5; ++i)
                                x[i] = xn[i];
                            cost = fitCost (x, g, tgt, res, J);
                            accepted = true;
                            lam = std::max (lam * 0.3, 1.0e-9);
                        }
                    }
                }
                if (! accepted)
                    lam *= 5.0;
            }
            if (! accepted)
                break;
        }
        return cost;
    }

    inline void toFit (const Bq& c, double x[5]) noexcept
    {
        x[0] = std::abs (c.b0 + c.b1 + c.b2);
        x[1] = std::abs (c.b0 - c.b1 + c.b2);
        x[2] = -4.0 * c.b0 * c.b2;
        x[3] = c.a1;
        x[4] = c.a2;
    }

    inline bool fromFit (const double x[5], Bq& out) noexcept
    {
        const double sB0 = std::abs (x[0]), sB1 = std::abs (x[1]);
        const double W = 0.5 * (sB0 + sB1);
        if (W * W + x[2] < 0.0)
            return false;
        const double root = std::sqrt (W * W + x[2]);
        out.b0 = 0.5 * (W + root);
        out.b1 = 0.5 * (sB0 - sB1);
        out.b2 = W - out.b0;
        out.a1 = x[3];
        out.a2 = x[4];
        return finite (out) && stable (out);
    }

    /** Start point from the matched-Z poles of the prototype and a least-squares (relative error) numerator. */
    inline bool lsStart (const A2& a, double w0, const Grid& g, const double* tgt, double x[5]) noexcept
    {
        double p1, p2;
        if (std::abs (a.d2) < 1.0e-12)
        {
            p1 = -std::exp (-a.d0 / a.d1 * w0);
            p2 = 0.0;
        }
        else
        {
            const double disc = a.d1 * a.d1 - 4.0 * a.d2 * a.d0;
            if (disc < 0.0)
            {
                const double r = std::exp (-a.d1 / (2.0 * a.d2) * w0), wd = std::sqrt (-disc) / (2.0 * a.d2);
                p1 = -2.0 * r * std::cos (wd * w0);
                p2 = r * r;
            }
            else
            {
                const double sq = std::sqrt (disc);
                const double z1 = std::exp ((-a.d1 + sq) / (2.0 * a.d2) * w0), z2 = std::exp ((-a.d1 - sq) / (2.0 * a.d2) * w0);
                p1 = -(z1 + z2);
                p2 = z1 * z2;
            }
        }
        if (! (std::abs (p2) < 0.9995 && std::abs (p1) < 1.0 + p2 - 1.0e-4))
            return false;
        const double u = 1.0 + p1 + p2, v = 1.0 - p1 + p2, A0 = u * u, A1 = v * v, A2c = -4.0 * p2;
        double M[3][3] = {}, rhs[3] = {};
        for (int k = 0; k < kFitPts; ++k)
        {
            const double D = std::max (1.0e-300, A0 * g.c0[k] + A1 * g.c1[k] + A2c * g.c2[k]);
            const double T = std::exp (tgt[k]);
            const double w = 1.0 / (T * D);
            const double c[3] = { g.c0[k] * w, g.c1[k] * w, g.c2[k] * w };
            for (int i = 0; i < 3; ++i)
            {
                rhs[i] += c[i];
                for (int j = 0; j < 3; ++j)
                    M[i][j] += c[i] * c[j];
            }
        }
        // solve the 3x3 system by Cramer's rule
        auto det3 = [] (double m[3][3]) {
            return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
                   + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        };
        const double d = det3 (M);
        if (std::abs (d) < 1.0e-300)
            return false;
        double B[3];
        for (int c = 0; c < 3; ++c)
        {
            double Mc[3][3];
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    Mc[i][j] = j == c ? rhs[i] : M[i][j];
            B[c] = det3 (Mc) / d;
        }
        B[0] = std::max (B[0], 1.0e-10);
        B[1] = std::max (B[1], 1.0e-10);
        const double W = 0.5 * (std::sqrt (B[0]) + std::sqrt (B[1]));
        B[2] = std::max (B[2], -W * W + 1.0e-12);
        x[0] = std::sqrt (B[0]);
        x[1] = std::sqrt (B[1]);
        x[2] = B[2];
        x[3] = p1;
        x[4] = p2;
        return std::isfinite (x[0]) && std::isfinite (x[1]) && std::isfinite (x[2]);
    }
} // namespace detail

/** Digital biquad for a section spec at sample rate fs. At low frequencies the pre-warped bilinear transform is
    used. Higher up, a bell, shelf or second-order filter is fitted to the analog prototype's magnitude over
    20 Hz ... 0.45 fs (log-magnitude least squares over the poles and the numerator), starting from the
    magnitude-matched design, so the response does not cramp near Nyquist. `memory` (optional) makes repeated
    designs of a slowly moving section cheap. */
inline Bq design (const Spec& s, double fs, FitMemory* memory = nullptr) noexcept
{
    if (s.kind == Kind::Off)
        return {};
    const double f0 = std::clamp (s.freq, 1.0, 0.49 * fs);
    const double w0 = 2.0 * kPi * f0 / fs;
    const double K = 1.0 / std::tan (0.5 * w0);
    bool first = false;
    const auto a = detail::prototype (s, first);
    const Bq bl = first ? detail::bilinear1 (a.n1, a.n0, a.d1, a.d0, K) : detail::bilinear2 (a, K);
    if (w0 < 0.1)
        return bl;
    const Bq mt = first ? detail::matched1 (a.n1, a.n0, a.d1, a.d0, w0, bl) : detail::matched2 (a, w0, bl);
    const bool fitKind = s.kind == Kind::Bell || s.kind == Kind::LowShelf || s.kind == Kind::HighShelf
                         || s.kind == Kind::LowShelf1 || s.kind == Kind::HighShelf1 || s.kind == Kind::LowPass2
                         || s.kind == Kind::HighPass2;
    if (! fitKind)
        return mt;

    const auto& g = detail::grid (fs);
    double tgt[detail::kFitPts];
    for (int k = 0; k < detail::kFitPts; ++k)
    {
        const double m = detail::mag2 (a, g.f[k] / f0);
        tgt[k] = std::log (std::max (1.0e-6, m * m));
    }

    double best[5];
    double bestCost = 1.0e300;
    bool have = false;
    if (memory != nullptr && memory->valid && memory->kind == s.kind)
    {
        for (int i = 0; i < 5; ++i)
            best[i] = memory->x[i];
        bestCost = detail::runFit (best, g, tgt, 4);
        have = bestCost < 2.0e-3;
    }
    if (! have)
    {
        double starts[3][5];
        bool ok[3] = { false, false, false };
        const Bq cand[2] = { mt, bl };
        for (int i = 0; i < 2; ++i)
            if (detail::finite (cand[i]) && detail::stable (cand[i]))
            {
                detail::toFit (cand[i], starts[i]);
                ok[i] = true;
            }
        ok[2] = detail::lsStart (a, w0, g, tgt, starts[2]);
        for (int n = 0; n < 3; ++n)
        {
            const int i = n == 0 ? 2 : n - 1; // least-squares start first, the others only if it is poor
            if (! ok[i] || bestCost < 2.0e-3)
                continue;
            const double c = detail::runFit (starts[i], g, tgt, 28);
            if (c < bestCost)
            {
                bestCost = c;
                for (int k = 0; k < 5; ++k)
                    best[k] = starts[i][k];
            }
        }
    }
    Bq out;
    if (bestCost < 1.0e299 && detail::fromFit (best, out))
    {
        if (memory != nullptr)
        {
            for (int i = 0; i < 5; ++i)
                memory->x[i] = best[i];
            memory->valid = true;
            memory->kind = s.kind;
        }
        return out;
    }
    if (memory != nullptr)
        memory->valid = false;
    return mt;
}

inline double magnitudeSquared (const Bq& c, double fs, double hz) noexcept
{
    const double w = 2.0 * kPi * hz / fs;
    const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2.0 * w), s2 = std::sin (2.0 * w);
    const double nr = c.b0 + c.b1 * c1 + c.b2 * c2, ni = -(c.b1 * s1 + c.b2 * s2);
    const double dr = 1.0 + c.a1 * c1 + c.a2 * c2, di = -(c.a1 * s1 + c.a2 * s2);
    const double den = dr * dr + di * di;
    return den > 1.0e-300 ? (nr * nr + ni * ni) / den : 1.0e30;
}

inline double magnitudeDb (const Bq& c, double fs, double hz) noexcept
{
    return 10.0 * std::log10 (std::max (1.0e-30, magnitudeSquared (c, fs, hz)));
}

/** Response in dB of the continuous-time prototype (what the digital design should reproduce). */
inline double analogMagnitudeDb (const Spec& s, double hz) noexcept
{
    bool first = false;
    const auto a = detail::prototype (s, first);
    const double w = hz / std::max (1.0, s.freq);
    return 20.0 * std::log10 (std::max (1.0e-30, detail::mag2 (a, w)));
}

inline double responseDb (const Spec& s, double fs, double hz) noexcept
{
    return s.kind == Kind::Off ? 0.0 : magnitudeDb (design (s, fs), fs, hz);
}

// ------------------------------------------------------------------------------------------ stage
/** One filter section for one channel. setTarget() once per chunk, advance() then process(). Parameters glide
    (frequency and Q in the log domain, gain in dB) so stepped controls do not click. A bell or shelf with no
    gain costs nothing. */
class Stage
{
public:
    void prepare (double sampleRate, double glideSeconds = 0.012) noexcept
    {
        fs = sampleRate;
        glide = glideSeconds;
        reset();
    }

    void reset() noexcept
    {
        z1 = z2 = 0.0;
        init = false;
        cur = tgt = {};
        c = {};
        memory.valid = false;
    }

    void setTarget (const Spec& s) noexcept { tgt = s; }

    void advance (int n) noexcept
    {
        if (tgt.kind == Kind::Off)
        {
            cur.kind = Kind::Off;
            init = false;
            return;
        }
        const bool gainful = tgt.hasGain();
        if (! init || cur.kind != tgt.kind)
        {
            const bool wasOff = ! init || cur.kind == Kind::Off;
            const Kind k = tgt.kind;
            if (cur.kind != k || ! init)
            {
                z1 = z2 = 0.0;
                cur = tgt;
                if (gainful && wasOff)
                    cur.gainDb = 0.0; // fade in from nothing
            }
            init = true;
            dirty = true;
        }
        const double a = 1.0 - std::exp (-(double) n / (fs * glide));
        auto follow = [&] (double& v, double t, double eps) { if (v != t) { v = std::abs (t - v) < eps ? t : v + a * (t - v); dirty = true; } };
        if (gainful && std::abs (tgt.gainDb) < 1.0e-4 && std::abs (cur.gainDb) < 1.0e-3)
        {
            cur = tgt;
            cur.gainDb = 0.0;
            active = false;
            z1 = z2 = 0.0;
            return;
        }
        const double lf = std::log (cur.freq), lt = std::log (std::clamp (tgt.freq, 1.0, 0.49 * fs));
        double nf = lf;
        follow (nf, lt, 1.0e-5);
        cur.freq = std::exp (nf);
        double lq = std::log (std::max (cur.q, 0.02));
        follow (lq, std::log (std::max (tgt.q, 0.02)), 1.0e-5);
        cur.q = std::exp (lq);
        if (gainful)
            follow (cur.gainDb, tgt.gainDb, 5.0e-4);
        active = true;
        if (dirty)
        {
            c = design (cur, fs, &memory);
            dirty = false;
        }
    }

    bool isActive() const noexcept { return tgt.kind != Kind::Off && active && init; }

    void process (double* x, int n) noexcept
    {
        if (! isActive())
            return;
        for (int i = 0; i < n; ++i)
        {
            const double in = x[i];
            const double out = c.b0 * in + z1;
            z1 = c.b1 * in - c.a1 * out + z2;
            z2 = c.b2 * in - c.a2 * out;
            x[i] = out;
        }
        if (std::abs (z1) < 1.0e-30) z1 = 0.0;
        if (std::abs (z2) < 1.0e-30) z2 = 0.0;
    }

    const Bq& coeffs() const noexcept { return c; }

private:
    double fs = 44100.0, glide = 0.012, z1 = 0.0, z2 = 0.0;
    Spec cur, tgt;
    Bq c;
    FitMemory memory;
    bool init = false, dirty = true, active = false;
};

// -------------------------------------------------------------------------------------- saturator
/** Level-dependent soft saturation y = tanh (g u) / g (identity for small signals, so it is transparent at low
    drive). Optional low-frequency emphasis: the signal is pre-emphasised below about 350 Hz before the curve and
    de-emphasised after it, so low frequencies saturate (and generate harmonics) much more than highs, like a
    magnetic core. Optional asymmetry adds even harmonics. First-order anti-derivative anti-aliasing. */
class Saturator
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        gSmooth = std::exp (-1.0 / (0.02 * fs));
        reset();
        setEmphasis (emphasis);
    }

    void reset() noexcept
    {
        for (auto& s : st)
            s = {};
        g = target;
    }

    /** drive 0..1; `range` is the extra curve gain reached at full drive (about 1 = subtle, 5 = heavy). */
    void setDrive (double d, double range = 1.1) noexcept { target = d <= 0.0 ? 0.0 : 0.05 + range * d * d; }
    void setEmphasis (double e) noexcept
    {
        emphasis = std::clamp (e, 0.0, 1.0);
        const double wc = std::tan (kPi * 350.0 / fs);                      // pre-warped corner (K = 1)
        const double wl = wc / (1.0 + 11.0 * emphasis);
        // H(s) = (s + wc) / (s + wl), bilinear with s = (1 - z^-1) / (1 + z^-1)
        const double a0 = 1.0 + wl;
        pre = { (1.0 + wc) / a0, (wc - 1.0) / a0, (wl - 1.0) / a0 };
        post = { a0 / (1.0 + wc), (wl - 1.0) / (1.0 + wc), (wc - 1.0) / (1.0 + wc) };
        // post = inverse: b = {a0, wl-1}/(1+wc), a1 = (wc-1)/(1+wc)
    }
    void setAsymmetry (double a) noexcept { bias = std::clamp (a, 0.0, 1.0) * 0.35; }
    bool isActive() const noexcept { return target > 0.0 || g > 1.0e-4; }

    double process (double x, int ch) noexcept
    {
        g = target + gSmooth * (g - target);
        if (g < 1.0e-4)
            return x;
        auto& s = st[ch & 1];
        double u = x;
        if (emphasis > 0.0)
        {
            const double y = pre.b0 * u + s.p1;
            s.p1 = pre.b1 * u - pre.a1 * y;
            u = y;
        }
        const double v = u + bias;
        double y;
        const double du = v - s.last;
        if (std::abs (du) < 1.0e-5)
            y = std::tanh (g * 0.5 * (v + s.last)) / g;
        else
            y = (lncosh (g * v) - lncosh (g * s.last)) / (g * g * du);
        s.last = v;
        y -= std::tanh (g * bias) / g;
        if (emphasis > 0.0)
        {
            const double o = post.b0 * y + s.q1;
            s.q1 = post.b1 * y - post.a1 * o;
            y = o;
        }
        if (bias > 0.0) // DC blocker
        {
            const double o = y - s.dcx + 0.9993 * s.dcy;
            s.dcx = y;
            s.dcy = o;
            y = o;
        }
        if (std::abs (s.p1) < 1.0e-30) s.p1 = 0.0;
        if (std::abs (s.q1) < 1.0e-30) s.q1 = 0.0;
        return y;
    }

private:
    static double lncosh (double x) noexcept
    {
        const double a = std::abs (x);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531;
    }

    struct State { double p1 = 0.0, q1 = 0.0, last = 0.0, dcx = 0.0, dcy = 0.0; };
    struct Coef { double b0, b1, a1; };

    double fs = 44100.0, gSmooth = 0.999, g = 0.0, target = 0.0, emphasis = 0.0, bias = 0.0;
    Coef pre { 1.0, 0.0, 0.0 }, post { 1.0, 0.0, 0.0 };
    State st[2];
};

/** Very quiet deterministic hiss (about -84 dBFS), for the optional noise switches. */
class Hiss
{
public:
    double next() noexcept
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        const double w = (double) s / 2147483648.0 - 1.0;
        lp += 0.2 * (w - lp);
        return lp * 1.2e-4;
    }

private:
    uint32_t s = 0x2468ace1u;
    double lp = 0.0;
};

/** Bounded output: transparent below +-16, soft above. */
inline double softBound (double x) noexcept
{
    constexpr double knee = 16.0, span = 8.0;
    const double a = std::abs (x);
    if (a <= knee)
        return x;
    const double y = knee + span * std::tanh ((a - knee) / span);
    return x < 0.0 ? -y : y;
}

// ------------------------------------------------------------------------------ stepped parameters
inline juce::String hzLabel (double hz)
{
    if (hz <= 0.0)
        return "Off";
    if (hz >= 1000.0)
    {
        const double k = hz / 1000.0;
        return juce::String (k, std::abs (k - std::round (k)) < 0.001 ? 0 : (std::abs (k * 10.0 - std::round (k * 10.0)) < 0.001 ? 1 : 2)) + " kHz";
    }
    return juce::String (hz, std::abs (hz - std::round (hz)) < 0.001 ? 0 : 1) + " Hz";
}

inline int nearestIndex (const std::vector<float>& values, float hz) noexcept
{
    int best = 0;
    for (int i = 1; i < (int) values.size(); ++i)
        if (std::abs (std::log (std::max (1.0f, values[(size_t) i]) / std::max (1.0f, hz)))
            < std::abs (std::log (std::max (1.0f, values[(size_t) best]) / std::max (1.0f, hz))))
            best = i;
    return best;
}

/** A frequency chosen from a list: the host parameter is the step index (0..N-1, step 1), shown as the frequency.
    A list value of 0 means "Off". */
inline std::unique_ptr<juce::AudioParameterFloat> makeSteppedFreq (const char* id, const char* name,
                                                                   const std::vector<float>& values, int defaultIndex)
{
    const float top = (float) (values.size() - 1);
    return core::makeFloat (id, name, core::linearRange (0.0f, top, 1.0f), (float) defaultIndex, {}, 0,
                            [values] (float v, int) { return hzLabel (values[(size_t) std::clamp ((int) std::lround (v), 0, (int) values.size() - 1)]); },
                            [values] (const juce::String& t)
                            {
                                const auto s = t.trim().toLowerCase();
                                if (s.startsWith ("off"))
                                    return (float) nearestIndex (values, 0.0f);
                                return (float) nearestIndex (values, core::parseFrequency (t));
                            });
}

inline float stepValue (const std::vector<float>& values, float rawIndex) noexcept
{
    return values[(size_t) std::clamp ((int) std::lround (rawIndex), 0, (int) values.size() - 1)];
}
} // namespace ofx::eqkit
