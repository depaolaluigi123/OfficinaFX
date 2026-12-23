// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::headphonesspeakersim::ids
{
inline constexpr const char* angle = "angle";
inline constexpr const char* distance = "distance";
inline constexpr const char* room = "room";
inline constexpr const char* headSize = "headSize";
inline constexpr const char* bassTone = "bassTone";
inline constexpr const char* amount = "amount";
inline constexpr const char* check = "check";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::headphonesspeakersim::ids

namespace ofx::headphonesspeakersim
{
/** Indices of the `check` choice. */
enum Check
{
    kCheckStereo = 0,
    kCheckMono,
    kCheckSides,
    kNumChecks
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::headphonesspeakersim
