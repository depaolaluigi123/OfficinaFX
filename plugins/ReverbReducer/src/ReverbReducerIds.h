// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::reverbreducer::ids
{
inline constexpr const char* xoverLowMid = "xoverLowMid";
inline constexpr const char* xoverMidHigh = "xoverMidHigh";
inline constexpr const char* reduce[3] = { "reduceLow", "reduceMid", "reduceHigh" };
inline constexpr const char* enhance[3] = { "enhanceLow", "enhanceMid", "enhanceHigh" };
inline constexpr const char* bandGain[3] = { "bandGainLow", "bandGainMid", "bandGainHigh" };
inline constexpr const char* reverbAuto = "reverbAuto";
inline constexpr const char* reverbTime = "reverbTime";
inline constexpr const char* smoothing = "smoothing";
inline constexpr const char* listen = "listen";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::reverbreducer::ids

namespace ofx::reverbreducer
{
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR
};
enum Listen
{
    kOutput = 0,
    kReverbOnly,
    kDirectOnly
};
} // namespace ofx::reverbreducer
