// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::humreducer::ids
{
inline constexpr const char* frequency = "frequency";
inline constexpr const char* autoFreq = "autoFrequency";
inline constexpr const char* harmonics = "harmonics";
inline constexpr const char* gain[8] = { "notchGain1", "notchGain2", "notchGain3", "notchGain4",
                                         "notchGain5", "notchGain6", "notchGain7", "notchGain8" };
inline constexpr const char* slope = "slope";
inline constexpr const char* q = "q";
inline constexpr const char* includeEven = "includeEven";
inline constexpr const char* filterType = "filterType";
inline constexpr const char* hpfOn = "hpfOn";
inline constexpr const char* hpfFreq = "hpfFrequency";
inline constexpr const char* hpfSlope = "hpfSlope";
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* testTone = "testTone";
inline constexpr const char* listen = "listen";
inline constexpr const char* inGain = "inGain";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::humreducer::ids

namespace ofx::humreducer
{
enum MeterSlot
{
    kMeterOut = 0,
    kMeterRemoved
};
enum FilterType
{
    kNotchComb = 0,
    kAdaptive
};
} // namespace ofx::humreducer
