// Officina Clipping Repair - level histogram (audio thread writes, GUI reads) and the clipping finder. GPLv3.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace ofx::clippingrepair
{
inline constexpr int kHistBins = 460;           ///< 0.1 dB bins from -40 to +6 dBFS
inline constexpr double kHistLoDb = -40.0;
inline constexpr double kHistStepDb = 0.1;
inline constexpr double kMinThresholdDb = -36.0, kMaxThresholdDb = 0.0;

using Counts = std::array<std::uint32_t, (size_t) kHistBins>;

inline double histBinLowDb (int bin) noexcept { return kHistLoDb + kHistStepDb * bin; }

/** Bin of a level in dB (clamped to the table); levels below the table give -1. */
inline int histBinOf (double db) noexcept
{
    if (db < kHistLoDb)
        return -1;
    return std::min (kHistBins - 1, (int) std::floor ((db - kHistLoDb) / kHistStepDb));
}

struct Finding
{
    bool found = false;
    double thresholdDb = 0.0;
};

namespace detail
{
    /** One sign. The clipped samples of a sharply clipped signal all have the same value, so the whole
        pile may sit in a single 0.1 dB bin: the pile is therefore measured over the three bins that end at
        the top one (two of them may be empty), as a mean per bin, against the mean of the twelve bins
        below them. Natural peaks fall off towards the top; a pile is several times denser than what is
        just under it. Returns the level of the lower edge of the pile (the bin top - 2). */
    inline bool clippedSign (const Counts& c, double& pileEdgeDb) noexcept
    {
        int top = -1;
        for (int b = kHistBins - 1; b >= 0; --b)
            if (c[(size_t) b] >= 3)
            {
                top = b;
                break;
            }
        if (top < 14) // needs the pile (3 bins) and 12 bins under it
            return false;
        const double pile = (double) c[(size_t) top] + (double) c[(size_t) top - 1] + (double) c[(size_t) top - 2];
        double below = 0.0;
        for (int b = top - 14; b <= top - 3; ++b)
            below += (double) c[(size_t) b];
        const double body = std::max (0.5, below / 12.0);
        // Light clipping: fewer samples, but all in one bin that stands out from its neighbours as well. Natural
        // peaks do not do that (the peak of a sine: at most 2.5 times the next bin).
        const double hi = std::max ({ (double) c[(size_t) top], (double) c[(size_t) top - 1], (double) c[(size_t) top - 2] });
        const double mid = pile - hi - std::min ({ (double) c[(size_t) top], (double) c[(size_t) top - 1], (double) c[(size_t) top - 2] });
        const bool sharp = hi >= 5.0 * body && hi >= 3.0 * mid;
        if (pile < 8.0 || (pile / 3.0 < 4.0 * body && ! sharp))
            return false;
        pileEdgeDb = histBinLowDb (top - 2);
        return true;
    }
} // namespace detail

/** Looks for a pile-up of samples at the top of the level distribution, on either sign. The threshold
    returned is 0.1 dB under the lower edge of the pile, clamped to the parameter range. */
inline Finding findClipping (const Counts& positive, const Counts& negative) noexcept
{
    Finding f;
    double lowest = 1.0e9, edge = 0.0;
    for (const Counts* c : { &positive, &negative })
        if (detail::clippedSign (*c, edge))
            lowest = std::min (lowest, edge);
    if (lowest < 1.0e8)
    {
        f.found = true;
        f.thresholdDb = std::min (kMaxThresholdDb, std::max (kMinThresholdDb, lowest - 0.1));
    }
    return f;
}

/** Counts of input samples per 0.1 dB bin, separately for positive and negative samples. Written by one
    thread (audio), read by another (GUI) with relaxed atomics. */
class LevelHistogram
{
public:
    LevelHistogram() noexcept { clear(); }

    void clear() noexcept
    {
        for (int b = 0; b < kHistBins; ++b)
        {
            pos[(size_t) b].store (0, std::memory_order_relaxed);
            neg[(size_t) b].store (0, std::memory_order_relaxed);
        }
    }

    /** Audio thread only. */
    void add (float x) noexcept
    {
        const float ax = std::abs (x);
        if (ax < 0.01f) // -40 dBFS
            return;
        const int bin = histBinOf (20.0 * std::log10 ((double) ax));
        if (bin < 0)
            return;
        auto& a = (x > 0.0f ? pos : neg)[(size_t) bin];
        a.store (a.load (std::memory_order_relaxed) + 1u, std::memory_order_relaxed);
    }

    /** Audio thread only: halves every count (the oldest material fades out). */
    void halve() noexcept
    {
        for (int b = 0; b < kHistBins; ++b)
        {
            auto& p = pos[(size_t) b];
            auto& n = neg[(size_t) b];
            p.store (p.load (std::memory_order_relaxed) >> 1, std::memory_order_relaxed);
            n.store (n.load (std::memory_order_relaxed) >> 1, std::memory_order_relaxed);
        }
    }

    void copyTo (Counts& p, Counts& n) const noexcept
    {
        for (size_t b = 0; b < (size_t) kHistBins; ++b)
        {
            p[b] = pos[b].load (std::memory_order_relaxed);
            n[b] = neg[b].load (std::memory_order_relaxed);
        }
    }

private:
    std::array<std::atomic<std::uint32_t>, (size_t) kHistBins> pos, neg;
};
} // namespace ofx::clippingrepair
