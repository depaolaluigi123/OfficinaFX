// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::vibe::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* speed = "speed";
inline constexpr const char* sync = "sync";
inline constexpr const char* intensity = "intensity";
inline constexpr const char* asymmetry = "asymmetry";
inline constexpr const char* inertia = "inertia";
inline constexpr const char* centre = "centre";
inline constexpr const char* spread = "spread";
inline constexpr const char* feedback = "feedback";
inline constexpr const char* drive = "drive";
inline constexpr const char* phase = "stereoPhase";
inline constexpr const char* mix = "mix";
inline constexpr const char* volume = "volume";
} // namespace ofx::vibe::ids

namespace ofx::vibe
{
enum Mode { kChorus = 0, kVibrato };
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::vibe
