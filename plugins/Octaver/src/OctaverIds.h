// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::octaver::ids
{
inline constexpr const char* engine = "engine";
// voices in the order of the Voice enum
inline constexpr const char* level[5] = { "sub2Level", "sub1Level", "dryLevel", "up1Level", "up2Level" };
inline constexpr const char* on[5] = { "sub2On", "sub1On", "dryOn", "up1On", "up2On" };
inline constexpr const char* pan[5] = { "sub2Pan", "sub1Pan", "dryPan", "up1Pan", "up2Pan" };
inline constexpr const char* subTone = "subTone";
inline constexpr const char* subDrive = "subDrive";
inline constexpr const char* lowCut = "lowCut";
inline constexpr const char* upTone = "upTone";
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* mix = "mix";
inline constexpr const char* output = "output";
} // namespace ofx::octaver::ids

namespace ofx::octaver
{
enum Voice { kSub2 = 0, kSub1, kDry, kUp1, kUp2, kVoices };
enum EngineType { kMonoEngine = 0, kPolyEngine };
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::octaver
