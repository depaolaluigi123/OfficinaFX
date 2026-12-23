// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::eqmatch::ids
{
inline constexpr const char* learnSource = "learnSource";
inline constexpr const char* learnReference = "learnReference";
inline constexpr const char* amount = "amount";
inline constexpr const char* smoothing = "smoothing";
inline constexpr const char* lowFreq = "lowFreq";
inline constexpr const char* highFreq = "highFreq";
inline constexpr const char* maxGain = "maxGain";
inline constexpr const char* phase = "phase";
inline constexpr const char* levelMatch = "levelMatch";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::eqmatch::ids

namespace ofx::eqmatch
{
/** Indices of the `phase` choice. */
enum Phase
{
    kLinear = 0,
    kMinimum,
    kNumPhases
};

/** The two measured curves. */
enum Slot
{
    kSource = 0,
    kReference,
    kNumSlots
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::eqmatch
