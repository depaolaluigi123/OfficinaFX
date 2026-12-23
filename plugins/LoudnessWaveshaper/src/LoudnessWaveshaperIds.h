// Parameter ids (stored in sessions: never rename).
#pragma once

namespace ofx::loudnesswaveshaper::ids
{
inline constexpr const char* inGain = "inGain";
inline constexpr const char* effect = "effect";
inline constexpr const char* curve = "curve";
inline constexpr const char* bandSplit = "bandSplit";
inline constexpr const char* clip0dB = "clip0dB";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* inOn = "inOn";
} // namespace ofx::loudnesswaveshaper::ids

namespace ofx::loudnesswaveshaper
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::loudnesswaveshaper
