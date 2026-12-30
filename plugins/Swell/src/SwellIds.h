// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::swell::ids
{
inline constexpr const char* attack = "attack";
inline constexpr const char* sync = "sync";
inline constexpr const char* curve = "curve";
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* retrigger = "retrigger";
inline constexpr const char* threshold = "threshold";
inline constexpr const char* hold = "hold";
inline constexpr const char* release = "release";
inline constexpr const char* depth = "depth";
inline constexpr const char* filter = "filterAmount";
inline constexpr const char* resonance = "resonance";
inline constexpr const char* lookAhead = "lookAhead";
inline constexpr const char* source = "triggerSource";
inline constexpr const char* mix = "mix";
inline constexpr const char* output = "output";
} // namespace ofx::swell::ids

namespace ofx::swell
{
enum Curve { kLinear = 0, kExponential, kSShape };
enum Retrigger { kEveryNote = 0, kAfterSilence };
enum Source { kFromInput = 0, kFromSidechain };
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::swell
