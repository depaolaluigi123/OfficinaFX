// Parameter ids (stable: stored in sessions).
#pragma once

namespace ofx::lofi::ids
{
inline constexpr const char* bitDepth = "bitDepth";
inline constexpr const char* sampleRate = "sampleRate";
inline constexpr const char* aliasing = "aliasing";
inline constexpr const char* jitter = "jitter";
inline constexpr const char* saturation = "saturation";
inline constexpr const char* lpPre = "lpPre";
inline constexpr const char* lpPost = "lpPost";
inline constexpr const char* linkResampler = "linkResampler";
inline constexpr const char* power = "power";
inline constexpr const char* mix = "mix";
inline constexpr const char* inGain = "inGain";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::lofi::ids

namespace ofx::lofi
{
enum Aliasing { kRaw = 0, kFiltered };
} // namespace ofx::lofi
