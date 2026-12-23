// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::stereowidth::ids
{
inline constexpr const char* inputFormat = "inputFormat";
inline constexpr const char* outputFormat = "outputFormat";
inline constexpr const char* mode = "mode";
inline constexpr const char* gain = "gain";
inline constexpr const char* width = "width";
inline constexpr const char* rotation = "rotation";
inline constexpr const char* asymmetry = "asymmetry";
inline constexpr const char* swapLR = "swapLR";
inline constexpr const char* invL = "invL";
inline constexpr const char* invR = "invR";
inline constexpr const char* midGain = "midGain";
inline constexpr const char* sideGain = "sideGain";
inline constexpr const char* midMute = "midMute";
inline constexpr const char* sideMute = "sideMute";
inline constexpr const char* shuffle = "shuffle";
inline constexpr const char* shuffleFreq = "shuffleFreq";
inline constexpr const char* bassTrim = "bassTrim";
inline constexpr const char* spreadLow = "spreadLow";
inline constexpr const char* spreadMid = "spreadMid";
inline constexpr const char* spreadHigh = "spreadHigh";
inline constexpr const char* mix = "mix";
inline constexpr const char* monoBelow = "monoBelow";
} // namespace ofx::stereowidth::ids

namespace ofx::stereowidth
{
enum Format { kLR = 0, kMS };
enum Mode { kModeWidth = 0, kModeLowWidth, kHaasSpread };
} // namespace ofx::stereowidth
