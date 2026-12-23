// Parameter ids. Stable: they are stored in sessions, never rename them.
#pragma once

namespace ofx::clippingrepair::ids
{
inline constexpr const char* threshold = "threshold";
inline constexpr const char* quality = "quality";
inline constexpr const char* strength = "strength";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* monitor = "monitor";
} // namespace ofx::clippingrepair::ids

namespace ofx::clippingrepair
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterBoost ///< largest rebuilt peak, dB above the threshold
};
} // namespace ofx::clippingrepair
