// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::tuner::ids
{
inline constexpr const char* reference = "reference";
inline constexpr const char* tuning = "tuning";
inline constexpr const char* transpose = "transpose";
inline constexpr const char* mute = "mute";
} // namespace ofx::tuner::ids

namespace ofx::tuner
{
/** Indices of the `tuning` choice. */
enum Tuning
{
    kChromatic = 0,
    kGuitar,
    kGuitarDropD,
    kBass4,
    kBass5,
    kUkulele,
    kNumTunings
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::tuner
