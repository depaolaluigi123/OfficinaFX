// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::pseudostereo::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* spread = "spread";
inline constexpr const char* density = "density";
inline constexpr const char* centerFreq = "centerFreq";
inline constexpr const char* sweeps = "sweeps";
inline constexpr const char* lfSpread = "lfSpread";
inline constexpr const char* shape = "shape";
inline constexpr const char* delay = "delay";
inline constexpr const char* xFeed = "xFeed";
inline constexpr const char* width = "width";
inline constexpr const char* rotation = "rotation";
inline constexpr const char* invL = "invL";
inline constexpr const char* invR = "invR";
inline constexpr const char* swapLR = "swapLR";
inline constexpr const char* inGain = "inGain";
inline constexpr const char* tweak = "tweak";
} // namespace ofx::pseudostereo::ids

namespace ofx::pseudostereo
{
enum Mode { kComb = 0, kBandSplit, kCombBandSplit };
}
