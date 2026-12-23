// Parameter ids of Officina Analogizer. Stable: never change them after a release.
#pragma once

namespace ofx::analogizer::ids
{
inline constexpr const char* active = "active";
inline constexpr const char* intensity = "intensity"; ///< 0..100 %, default 50
} // namespace ofx::analogizer::ids

namespace ofx::analogizer
{
/** Meter slots (see ofx::core::MeterSource). Peaks in dBFS; LED slots hold the measured change in dB. */
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterLedL, ///< change (dB) the effect applies to channel 1 over the last ~20 ms; floor when idle
    kMeterLedR
};

/** Threshold (dB) above which an activity LED lights. */
inline constexpr float kLedThresholdDb = 0.1f;
} // namespace ofx::analogizer
