// Profile Noise Reducer: the curve of up to 24 points that is added to the profile line (in dB). No JUCE. GPLv3.
// Every point is an analogue prototype evaluated directly in closed form (the shapes of an equaliser in its
// "analogue" form, without effects of the sample rate): bell, shelves, tilt, cuts, notch, band-pass.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::noiseprofilereduction
{
inline constexpr int kCurvePoints = 24;
inline constexpr int kCurveGrid = 1024;                          ///< points of the log grid
inline constexpr double kCurveGridLoHz = 10.0, kCurveGridHiHz = 40000.0;
inline constexpr double kCurveMinDb = -100.0, kCurveMaxDb = 80.0; ///< limits of the sum of all points
inline constexpr int kNumCurveSlopes = 9;
inline constexpr int kMaxCurveSections = 8;

enum CurveType
{
    kBell = 0,
    kLowShelf,
    kHighShelf,
    kLowCut,
    kHighCut,
    kNotch,
    kBandPass,
    kTiltShelf,
    kNumCurveTypes
};

/** Parameters of one point. `slope` is the index of the slope list (0 = 6 dB/oct ... 8 = 96 dB/oct); shelves use
    6 dB/oct for index 0 and 12 dB/oct (with Q) otherwise. */
struct CurveBand
{
    bool on = false;
    int type = kBell;
    double freq = 1000.0, gainDb = 0.0, q = 1.0;
    int slope = 1;
};

inline bool curveTypeHasGain (int type) noexcept
{
    return type == kBell || type == kLowShelf || type == kHighShelf || type == kTiltShelf;
}
inline bool curveTypeHasSlope (int type) noexcept
{
    return type == kLowCut || type == kHighCut || type == kLowShelf || type == kHighShelf;
}
/** Filter order of a cut for a slope index (1, 2, 3, 4, 5, 6, 8, 12, 16). */
inline int curveCutOrder (int slopeIndex) noexcept
{
    static const int orders[kNumCurveSlopes] = { 1, 2, 3, 4, 5, 6, 8, 12, 16 };
    return orders[std::clamp (slopeIndex, 0, kNumCurveSlopes - 1)];
}

namespace curve_detail
{
    /** H(s) = (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0), s normalised to the frequency of the point. */
    struct A2
    {
        double n2, n1, n0, d2, d1, d0;
    };

    struct Sections
    {
        int count = 0;
        A2 s[kMaxCurveSections] {};
        void add (const A2& a) noexcept
        {
            if (count < kMaxCurveSections)
                s[count++] = a;
        }
    };

    inline double magnitudeSquared (const A2& a, double w) noexcept
    {
        const double w2 = w * w;
        const double nr = a.n0 - a.n2 * w2, ni = a.n1 * w, dr = a.d0 - a.d2 * w2, di = a.d1 * w;
        const double den = dr * dr + di * di;
        return den > 1.0e-300 ? (nr * nr + ni * ni) / den : 1.0e300;
    }

    inline A2 lowShelf2 (double gainDb, double q) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), r = std::sqrt (A) / q;
        return { A, A * r, A * A, A, r, 1.0 };
    }
    inline A2 highShelf2 (double gainDb, double q) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), r = std::sqrt (A) / q;
        return { A * A, A * r, A, 1.0, r, A };
    }

    inline Sections design (const CurveBand& b) noexcept
    {
        constexpr double kPi = 3.14159265358979323846;
        Sections out;
        const double gain = curveTypeHasGain (b.type) ? b.gainDb : 0.0;
        const double q = std::clamp (b.q, 0.02, 100.0);
        const double qKit = std::clamp (b.q, 0.05, 100.0); // bells and second-order shelves
        const double A = std::pow (10.0, gain / 40.0);
        switch (b.type)
        {
            case kBell: out.add ({ 1.0, A / qKit, 1.0, 1.0, 1.0 / (A * qKit), 1.0 }); break;
            case kLowShelf:
                if (b.slope <= 0)
                    out.add ({ 0.0, 1.0, A, 0.0, 1.0, 1.0 / A });
                else
                    out.add (lowShelf2 (gain, qKit));
                break;
            case kHighShelf:
                if (b.slope <= 0)
                    out.add ({ 0.0, A * A, A, 0.0, 1.0, A });
                else
                    out.add (highShelf2 (gain, qKit));
                break;
            case kLowCut:
            case kHighCut:
            {
                const bool hp = b.type == kLowCut;
                const int order = curveCutOrder (b.slope), pairs = order / 2;
                if (order & 1)
                    out.add (hp ? A2 { 0.0, 1.0, 0.0, 0.0, 1.0, 1.0 } : A2 { 0.0, 0.0, 1.0, 0.0, 1.0, 1.0 });
                // Butterworth poles: angle from the negative real axis k pi / N (odd N) or (2k - 1) pi / 2N (even N)
                double qs[kMaxCurveSections];
                for (int k = 1; k <= pairs; ++k)
                {
                    const double phi = (order & 1) ? k * kPi / order : (2 * k - 1) * kPi / (2.0 * order);
                    qs[k - 1] = 1.0 / (2.0 * std::cos (phi));
                }
                if (pairs > 0)
                    qs[pairs - 1] *= q / 0.70710678118654752; // the Q acts on the most resonant section
                for (int k = 0; k < pairs; ++k)
                {
                    const double inv = 1.0 / std::max (qs[k], 0.02);
                    out.add (hp ? A2 { 1.0, 0.0, 0.0, 1.0, inv, 1.0 } : A2 { 0.0, 0.0, 1.0, 1.0, inv, 1.0 });
                }
                break;
            }
            case kNotch: out.add ({ 1.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 }); break;
            case kBandPass: out.add ({ 0.0, 1.0 / q, 0.0, 1.0, 1.0 / q, 1.0 }); break;
            case kTiltShelf:
            {
                const double qs = std::clamp (0.5 * q, 0.25, 1.0);
                out.add (lowShelf2 (-0.5 * gain, qs));
                out.add (highShelf2 (0.5 * gain, qs));
                break;
            }
            default: break;
        }
        return out;
    }
} // namespace curve_detail

/** Response in dB of designed sections at w = frequency / frequency of the point. */
inline double curveSectionsDb (const curve_detail::Sections& sec, double w) noexcept
{
    double m = 1.0;
    for (int i = 0; i < sec.count; ++i)
        m *= curve_detail::magnitudeSquared (sec.s[i], w);
    return 10.0 * std::log10 (std::max (m, 1.0e-300));
}

/** Response of one point in dB at a frequency (no limit: the limit is applied to the sum). */
inline double curveBandDb (const CurveBand& b, double hz) noexcept
{
    return curveSectionsDb (curve_detail::design (b), std::max (hz, 1.0e-3) / std::max (b.freq, 1.0));
}

/** The sum of the active points on a log grid (10 Hz .. 40 kHz), kept up to date point by point: changing one
    point costs one point's grid plus the sum. Allocates only in the constructor. */
class CurveGrid
{
public:
    CurveGrid() : response ((size_t) kCurvePoints * kCurveGrid, 0.0), total ((size_t) kCurveGrid, 0.0) {}

    static double gridHz (int i) noexcept
    {
        return kCurveGridLoHz * std::pow (kCurveGridHiHz / kCurveGridLoHz, (double) i / (kCurveGrid - 1));
    }
    /** Position (0 .. kCurveGrid - 1) of a frequency on the grid. */
    static double gridPosition (double hz) noexcept
    {
        const double x = std::log (std::max (hz, 1.0e-3) / kCurveGridLoHz) / std::log (kCurveGridHiHz / kCurveGridLoHz)
                         * (kCurveGrid - 1);
        return std::clamp (x, 0.0, (double) (kCurveGrid - 1));
    }

    /** True if `bands` is not what the grid holds (cheap). */
    bool differs (const CurveBand* bands) const noexcept
    {
        for (int k = 0; k < kCurvePoints; ++k)
            if (! same (bands[k], applied[k]))
                return true;
        return false;
    }

    /** Brings the grid to `bands`; returns true if the sum changed. */
    bool update (const CurveBand* bands) noexcept
    {
        bool changed = false;
        for (int k = 0; k < kCurvePoints; ++k)
        {
            if (same (bands[k], applied[k]))
            {
                applied[k] = bands[k]; // parameters of an inactive point are not needed
                continue;
            }
            applied[k] = bands[k];
            changed = true;
            if (bands[k].on)
            {
                const auto sec = curve_detail::design (bands[k]);
                const double f0 = std::max (bands[k].freq, 1.0);
                double* r = &response[(size_t) k * kCurveGrid];
                for (int i = 0; i < kCurveGrid; ++i)
                    r[i] = curveSectionsDb (sec, gridHz (i) / f0);
            }
        }
        if (changed)
        {
            for (int i = 0; i < kCurveGrid; ++i)
            {
                double s = 0.0;
                for (int k = 0; k < kCurvePoints; ++k)
                    if (applied[k].on)
                        s += response[(size_t) k * kCurveGrid + (size_t) i];
                total[(size_t) i] = std::clamp (s, kCurveMinDb, kCurveMaxDb);
            }
        }
        return changed;
    }

    /** dB of the sum at a position of the grid (see gridPosition). */
    double atPosition (double x) const noexcept
    {
        const int i = std::min ((int) x, kCurveGrid - 2);
        return total[(size_t) i] + (x - i) * (total[(size_t) i + 1] - total[(size_t) i]);
    }
    double at (double hz) const noexcept { return atPosition (gridPosition (hz)); }

private:
    static bool same (const CurveBand& a, const CurveBand& b) noexcept
    {
        if (a.on != b.on)
            return false;
        return ! a.on || (a.type == b.type && a.freq == b.freq && a.q == b.q && a.slope == b.slope
                          && (! curveTypeHasGain (a.type) || a.gainDb == b.gainDb));
    }

    std::vector<double> response, total;
    CurveBand applied[kCurvePoints];
};

/** The sum of the active points at one frequency, computed directly (for the display: no grid, no limit of the
    grid, but the same limit of the sum). */
inline double curveSumDb (const CurveBand* bands, double hz) noexcept
{
    double s = 0.0;
    for (int k = 0; k < kCurvePoints; ++k)
        if (bands[k].on)
            s += curveBandDb (bands[k], hz);
    return std::clamp (s, kCurveMinDb, kCurveMaxDb);
}
} // namespace ofx::noiseprofilereduction
