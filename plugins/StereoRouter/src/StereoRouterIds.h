// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::stereoRouter::ids
{
inline constexpr const char* leftToLeft = "leftToLeft";
inline constexpr const char* leftToRight = "leftToRight";
inline constexpr const char* rightToLeft = "rightToLeft";
inline constexpr const char* rightToRight = "rightToRight";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* invertLeft = "invertLeft";
inline constexpr const char* invertRight = "invertRight";
} // namespace ofx::stereoRouter::ids

namespace ofx::stereoRouter
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::stereoRouter
