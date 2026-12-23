// Parameter ids (stable: stored in sessions).
#pragma once

namespace ofx::vinylsim::ids
{
inline constexpr const char* turntable = "turntable";
inline constexpr const char* cartridge = "cartridge";
inline constexpr const char* generation = "generation";
inline constexpr const char* noise = "noise";
inline constexpr const char* crackle = "crackle";
inline constexpr const char* clicks = "clicks";
inline constexpr const char* clicksDensity = "clicksDensity";
inline constexpr const char* scratches = "scratches";
inline constexpr const char* scratchRate = "scratchRate";
inline constexpr const char* hum = "hum";
inline constexpr const char* humFreq = "humFreq";
inline constexpr const char* wowRate = "wowRate";
inline constexpr const char* wowDepth = "wowDepth";
inline constexpr const char* flutterRate = "flutterRate";
inline constexpr const char* flutterDepth = "flutterDepth";
inline constexpr const char* armPosition = "armPosition";
inline constexpr const char* phaseDistortion = "phaseDistortion";
inline constexpr const char* pdLowCut = "pdLowCut";
inline constexpr const char* pdHighCut = "pdHighCut";
inline constexpr const char* riaaStage = "riaaStage";
inline constexpr const char* ampQuality = "ampQuality";
inline constexpr const char* needleQuality = "needleQuality";
inline constexpr const char* cableQuality = "cableQuality";
inline constexpr const char* duckNoise = "duckNoise";
inline constexpr const char* stopEffect = "stopEffect";
inline constexpr const char* drive = "drive";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* monitor = "monitor";
} // namespace ofx::vinylsim::ids

namespace ofx::vinylsim
{
enum MeterSlot { kMeterOutL = 0, kMeterOutR };
// Noise, crackle, clicks, scratches and hum controls (dB): the bottom of the knob (0 %) is -inf dB (gain 0),
// stored as kLevelOffDb; the next position (1 %) is kLevelMinDb; the top is 0 dB.
inline constexpr float kLevelMinDb = -99.0f;
inline constexpr float kLevelOffDb = -100.0f;
} // namespace ofx::vinylsim
