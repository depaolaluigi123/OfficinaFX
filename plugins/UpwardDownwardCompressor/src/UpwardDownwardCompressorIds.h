// Parameter ids (stored in sessions: never rename).
#pragma once

namespace ofx::upwarddownwardcompressor::ids
{
inline constexpr const char* lowLevel = "lowLevel";
inline constexpr const char* lowThr = "lowThr";
inline constexpr const char* highLevel = "highLevel";
inline constexpr const char* highThr = "highThr";
inline constexpr const char* leveler = "leveler";
inline constexpr const char* levelerSpeed = "levelerSpeed";
inline constexpr const char* gate = "gate";
inline constexpr const char* gateThr = "gateThr";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* ceiling = "ceiling";
} // namespace ofx::upwarddownwardcompressor::ids

namespace ofx::upwarddownwardcompressor
{
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR,
    kMeterReduction, ///< dB, positive
    kMeterBoost      ///< dB, positive
};

enum Speed
{
    kSlow = 0,
    kMedium,
    kFast
};
} // namespace ofx::upwarddownwardcompressor
