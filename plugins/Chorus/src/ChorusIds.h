// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::chorus::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* voices = "voices";
inline constexpr const char* rate = "rate";
inline constexpr const char* depth = "depth";
inline constexpr const char* delay = "delay";
inline constexpr const char* width = "width";
inline constexpr const char* lowCut = "lowCut";
inline constexpr const char* tone = "tone";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::chorus::ids

namespace ofx::chorus
{
/** Indices of the `mode` choice. */
enum Mode
{
    kChorus = 0,
    kEnsemble
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::chorus
