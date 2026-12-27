// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::rotary::ids
{
inline constexpr const char* speed = "speed";
inline constexpr const char* hornSlow = "hornSlow";
inline constexpr const char* hornFast = "hornFast";
inline constexpr const char* drumSlow = "drumSlow";
inline constexpr const char* drumFast = "drumFast";
inline constexpr const char* hornAccel = "hornAccel";
inline constexpr const char* hornDecel = "hornDecel";
inline constexpr const char* drumAccel = "drumAccel";
inline constexpr const char* drumDecel = "drumDecel";
inline constexpr const char* crossover = "crossover";
inline constexpr const char* drive = "drive";
inline constexpr const char* tone = "tone";
inline constexpr const char* balance = "balance";
inline constexpr const char* distance = "distance";
inline constexpr const char* angle = "angle";
inline constexpr const char* width = "width";
inline constexpr const char* cabinet = "cabinet";
inline constexpr const char* hornDoppler = "hornDoppler";
inline constexpr const char* hornDepth = "hornDepth";
inline constexpr const char* drumDoppler = "drumDoppler";
inline constexpr const char* drumDepth = "drumDepth";
inline constexpr const char* mix = "mix";
inline constexpr const char* output = "output";
inline constexpr const char* midi = "midiSwitch";
} // namespace ofx::rotary::ids

namespace ofx::rotary
{
enum Speed { kSlow = 0, kFast, kBrake };
enum MidiSwitch { kMidiOff = 0, kModWheel, kSustain };
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::rotary
