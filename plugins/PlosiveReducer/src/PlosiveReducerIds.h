// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::plosivereducer::ids
{
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* reduction = "reduction";
inline constexpr const char* frequency = "frequency";
inline constexpr const char* recovery = "recovery";
inline constexpr const char* monitor = "monitor";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::plosivereducer::ids

namespace ofx::plosivereducer
{
/** Indices of the `monitor` choice. */
enum Monitor
{
    kMonitorResult = 0,
    kMonitorRemoved,
    kNumMonitors
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterLow,       ///< level of the low band seen by the detector (dB, block maximum)
    kMeterReduction, ///< reduction in dB (positive, block maximum)
    kMeterThump      ///< 1 when a thump was being reduced during the block
};
} // namespace ofx::plosivereducer
