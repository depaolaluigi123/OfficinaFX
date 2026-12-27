// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::shimmer::ids
{
inline constexpr const char* pitchA = "pitchA";
inline constexpr const char* fineA = "fineA";
inline constexpr const char* levelA = "levelA";
inline constexpr const char* pitchB = "pitchB";
inline constexpr const char* fineB = "fineB";
inline constexpr const char* levelB = "levelB";
inline constexpr const char* amount = "amount";
inline constexpr const char* build = "build";
inline constexpr const char* decay = "decay";
inline constexpr const char* size = "size";
inline constexpr const char* preDelay = "preDelay";
inline constexpr const char* preSync = "preSync";
inline constexpr const char* diffusion = "diffusion";
inline constexpr const char* dampLow = "dampLow";
inline constexpr const char* dampHigh = "dampHigh";
inline constexpr const char* modDepth = "modDepth";
inline constexpr const char* modRate = "modRate";
inline constexpr const char* freeze = "freeze";
inline constexpr const char* tone = "tone";
inline constexpr const char* duck = "duck";
inline constexpr const char* width = "width";
inline constexpr const char* mix = "mix";
} // namespace ofx::shimmer::ids

namespace ofx::shimmer
{
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
}
