// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::feedback::ids
{
inline constexpr const char* engine = "engine";
inline constexpr const char* harmonic = "harmonic";
inline constexpr const char* onset = "onset";
inline constexpr const char* swell = "swell";
inline constexpr const char* decay = "decay";
inline constexpr const char* amount = "amount";
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* vibRate = "vibratoRate";
inline constexpr const char* vibDepth = "vibratoDepth";
inline constexpr const char* driveOn = "driveOn";
inline constexpr const char* drive = "drive";
inline constexpr const char* tone = "tone";
inline constexpr const char* fbTone = "feedbackTone";
inline constexpr const char* hold = "hold";
inline constexpr const char* range = "range";
inline constexpr const char* mix = "mix";
inline constexpr const char* output = "output";
} // namespace ofx::feedback::ids

namespace ofx::feedback
{
enum EngineType { kTone = 0, kString };
enum Harmonic { kUnison = 0, kOctave, kFifth, kTwoOctaves, kAuto };
enum Range { kGuitar = 0, kBass, kWide, kRanges };
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::feedback
