// Officina Click Reducer - data published by the engine for the graphs. GPLv3.
// One column = 5 ms of output-aligned data. The audio thread writes into a preallocated single-producer /
// single-consumer FIFO; nothing is allocated or locked at run time.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::clickreducer
{
namespace tune
{
inline constexpr double kClickL = 3.2;     // click / crackle: how fast the effective threshold flattens below 12 dB
inline constexpr double kPopL = 2.0;       // same for the pop section (gentler: bass notes must survive)
inline constexpr double kQSlope = 0.25;    // off-threshold floor: fraction of the on-threshold removed per dB below 12 dB
inline constexpr double kQMin = 0.25;      // lowest floor / on-threshold ratio (click, crackle)
inline constexpr double kPopQMin = 0.5;    // same for pop
inline constexpr double kSensRelax = 0.5;  // floor reduction at sensitivity 100 % (above 50 % only)
inline constexpr double kGapSplit = 4.0;   // quiet samples that close a region well below 12 dB (12 at and above)
inline constexpr double kRatioUp = 0.3;    // hysteresis ratio added well below 12 dB
inline constexpr double kDepthDb = 6.0;    // how far below 12 dB the two changes above are fully applied
inline constexpr int kLowOrder = 12;       // prediction order (12 or 16) used while a threshold is below 12 dB
} // namespace tune

/** Effective detection threshold (dB above the running mean) for a knob value of the click and crackle sections.
    Identity from 12 dB up; below it falls smoothly (C1, strictly monotonic) towards about +2 dB at -50, so every
    10 dB step of the knob widens the detection. */
inline double effectiveThreshold (double t) noexcept
{
    return t >= 12.0 ? t : 12.0 - tune::kClickL * std::log (1.0 + (12.0 - t) / tune::kClickL);
}

/** Same for the pop section: gentler, so that bass notes are not taken for pops. */
inline double effectivePopThreshold (double t) noexcept
{
    return t >= 12.0 ? t : 12.0 - tune::kPopL * std::log (1.0 + (12.0 - t) / tune::kPopL);
}

/** Off-threshold floor (linear, multiples of the running mean) for an on-threshold of onDb dB: 3 from 12 dB up,
    relaxed progressively below, and for sensitivity above 50 % (sens 0..1). */
inline double offFloor (double onDb, double sens, double qMin) noexcept
{
    double f = 3.0;
    if (onDb < 12.0)
        f = std::pow (10.0, onDb / 20.0) * std::max (qMin, 3.0 / 3.981071705534972 - tune::kQSlope * (12.0 - onDb));
    return f * (1.0 - tune::kSensRelax * std::max (0.0, (sens - 0.5) * 2.0));
}

struct Column
{
    float inMin = 0.0f, inMax = 0.0f, outMin = 0.0f, outMax = 0.0f; // linear
    float removed = 0.0f;                                            // peak of |input - output|, linear
    float popLevel = -60.0f, clickLevel = -60.0f;                    // dB over the running mean (peak in the column)
    float popThr = 0.0f, clickThr = 0.0f, crackleThr = 0.0f;         // effective on-thresholds in dB, dialogue boost included
    std::uint16_t popCount = 0, clickCount = 0, crackleCount = 0;    // repairs whose region starts in this column
    std::uint8_t boost = 0;
};

constexpr double kColumnSeconds = 0.005;

class ColumnFifo
{
public:
    static constexpr std::uint32_t kCapacity = 2048;

    ColumnFifo() : data (kCapacity) {}

    /** Audio thread. Drops the column when the FIFO is full. */
    bool push (const Column& c) noexcept
    {
        const auto w = wr.load (std::memory_order_relaxed), r = rd.load (std::memory_order_acquire);
        if (w - r >= kCapacity)
            return false;
        data[w & (kCapacity - 1)] = c;
        wr.store (w + 1, std::memory_order_release);
        return true;
    }

    /** GUI thread. */
    bool pop (Column& c) noexcept
    {
        const auto r = rd.load (std::memory_order_relaxed), w = wr.load (std::memory_order_acquire);
        if (r == w)
            return false;
        c = data[r & (kCapacity - 1)];
        rd.store (r + 1, std::memory_order_release);
        return true;
    }

    /** Set by the editor while it is open; with no reader nothing is stored. */
    void setReaderActive (bool on) noexcept { active.store (on, std::memory_order_release); }
    bool isReaderActive() const noexcept { return active.load (std::memory_order_acquire); }

private:
    std::vector<Column> data;
    std::atomic<std::uint32_t> wr { 0 }, rd { 0 };
    std::atomic<bool> active { false };
};
} // namespace ofx::clickreducer
