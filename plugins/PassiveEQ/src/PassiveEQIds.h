// Parameter ids of Officina Passive EQ. Stable: never change them after a release.
#pragma once

namespace ofx::passiveeq
{
namespace ids
{
    inline constexpr const char* section = "section";
    inline constexpr const char* lowFreq = "lowFreq";
    inline constexpr const char* lowBoost = "lowBoost";
    inline constexpr const char* lowAtten = "lowAtten";
    inline constexpr const char* highFreq = "highFreq";
    inline constexpr const char* highBoost = "highBoost";
    inline constexpr const char* bandwidth = "bandwidth";
    inline constexpr const char* highAttenFreq = "highAttenFreq";
    inline constexpr const char* highAtten = "highAtten";
    inline constexpr const char* lmFreq = "lmFreq";
    inline constexpr const char* lmPeak = "lmPeak";
    inline constexpr const char* midFreq = "midFreq";
    inline constexpr const char* midDip = "midDip";
    inline constexpr const char* hmFreq = "hmFreq";
    inline constexpr const char* hmPeak = "hmPeak";
    inline constexpr const char* tubeDrive = "tubeDrive";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* inOn = "inOn";
} // namespace ids

enum Section { kProgram = 0, kMid, kBoth };
enum MeterSlot { kMeterOutL = 0, kMeterOutR };
} // namespace ofx::passiveeq
