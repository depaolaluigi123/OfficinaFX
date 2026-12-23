// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::resonancesuppressor
{
namespace ids
{
    inline constexpr const char* depth = "depth";
    inline constexpr const char* sharpness = "sharpness";
    inline constexpr const char* selectivity = "selectivity";
    inline constexpr const char* notes = "notes";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* lowFreq = "lowFreq";
    inline constexpr const char* highFreq = "highFreq";
    inline constexpr const char* link = "link";
    inline constexpr const char* monitor = "monitor";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* outGain = "outGain";
} // namespace ids

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::resonancesuppressor
