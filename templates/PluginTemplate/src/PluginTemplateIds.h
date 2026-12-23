// Parameter ids. These are stable: never change them after a release (they are stored in sessions).
#pragma once

namespace ofx::pluginTemplate::ids
{
inline constexpr const char* gain = "gain";
inline constexpr const char* mode = "mode";
} // namespace ofx::pluginTemplate::ids

namespace ofx::pluginTemplate
{
/** Meter slots (see ofx::core::MeterSource). Levels in dB. */
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR
};

enum Mode
{
    kClean = 0,
    kSoft
};
} // namespace ofx::pluginTemplate