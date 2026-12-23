// Parameter ids (stored in sessions: never rename).
#pragma once

namespace ofx::autolevel::ids
{
inline constexpr const char* target = "target";
inline constexpr const char* rangeMin = "rangeMin";
inline constexpr const char* rangeMax = "rangeMax";
inline constexpr const char* speed = "speed";
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* musicSensitivity = "musicSensitivity";
inline constexpr const char* mode = "mode";
inline constexpr const char* controlGain = "riderGain";
inline constexpr const char* write = "write";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::autolevel::ids

namespace ofx::autolevel
{
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR
};

enum Speed
{
    kSlow = 0,
    kMedium,
    kFast
};

enum Mode
{
    kVocal = 0,
    kBass
};
} // namespace ofx::autolevel
