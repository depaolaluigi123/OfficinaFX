// Parameter ids (stored in sessions: never rename).
#pragma once

namespace ofx::exciter::ids
{
inline constexpr const char* type = "type";
inline constexpr const char* tune = "tune";
inline constexpr const char* harmonics = "harmonics";
inline constexpr const char* mix = "mix";
inline constexpr const char* drive = "drive";
inline constexpr const char* noise = "noise";
inline constexpr const char* mode = "mode";
inline constexpr const char* bandDrive[5] = { "bandDrive1", "bandDrive2", "bandDrive3", "bandDrive4", "bandDrive5" };
inline constexpr const char* bandWidth[5] = { "bandWidth1", "bandWidth2", "bandWidth3", "bandWidth4", "bandWidth5" };
inline constexpr const char* punch = "punch";
inline constexpr const char* direct = "direct";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::exciter::ids

namespace ofx::exciter
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::exciter
