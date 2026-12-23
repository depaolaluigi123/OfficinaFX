// Parameter ids (stable: stored in sessions).
#pragma once

namespace ofx::singleknobfx::ids
{
inline constexpr const char* type = "type";
inline constexpr const char* knob = "knob";
inline constexpr const char* resonance = "resonance";
inline constexpr const char* input = "input";
inline constexpr const char* offset = "offset";
inline constexpr const char* rate = "rate";
} // namespace ofx::singleknobfx::ids

namespace ofx::singleknobfx
{
enum Type { kTrebleBoost = 0, kSaturation, kFilterSweep, kLimiter, kLowBoost, kAutoCompressor, kTempoDucking, kRoomReverb, kNumTypes };
enum MeterSlot { kMeterOutL = 0, kMeterOutR };
} // namespace ofx::singleknobfx
