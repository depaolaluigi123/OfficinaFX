// Parameter ids of Officina Moving Sound Source. Stable: they are stored in sessions.
#pragma once

namespace ofx::movingsoundsource::ids
{
inline constexpr const char* startX = "startX";
inline constexpr const char* startY = "startY";
inline constexpr const char* endX = "endX";
inline constexpr const char* endY = "endY";
inline constexpr const char* bend = "bend";
inline constexpr const char* trackTime = "trackTime";
inline constexpr const char* sync = "sync";
inline constexpr const char* centerTime = "centerTime";
inline constexpr const char* direction = "direction";
inline constexpr const char* trigger = "trigger";
inline constexpr const char* manualPad = "manualPad";
inline constexpr const char* trigThreshold = "trigThreshold";
inline constexpr const char* scale = "scale";
inline constexpr const char* gainAmt = "gainAmt";
inline constexpr const char* panAmt = "panAmt";
inline constexpr const char* pitchAmt = "pitchAmt";
inline constexpr const char* airDampAmt = "airDampAmt";
inline constexpr const char* reverbAmt = "reverbAmt";
inline constexpr const char* reverbTime = "reverbTime";
inline constexpr const char* reverbBright = "reverbBright";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::movingsoundsource::ids

namespace ofx::movingsoundsource
{
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR
};

enum Direction
{
    kForward = 0,
    kReverse,
    kPingPong
};

enum TriggerMode
{
    kManual = 0,
    kHostPlay,
    kInputLevel
};
} // namespace ofx::movingsoundsource
