// Parameter ids of Officina Console EQ. Stable: never change them after a release.
#pragma once

namespace ofx::consoleeq
{
namespace ids
{
    inline constexpr const char* flavour = "flavour";
    inline constexpr const char* hpf = "hpf";
    inline constexpr const char* lpf = "lpf";
    inline constexpr const char* lfGain = "lfGain";
    inline constexpr const char* lfFreq = "lfFreq";
    inline constexpr const char* lfBell = "lfBell";
    inline constexpr const char* lmfGain = "lmfGain";
    inline constexpr const char* lmfFreq = "lmfFreq";
    inline constexpr const char* lmfQ = "lmfQ";
    inline constexpr const char* lmfDiv3 = "lmfDiv3";
    inline constexpr const char* hmfGain = "hmfGain";
    inline constexpr const char* hmfFreq = "hmfFreq";
    inline constexpr const char* hmfQ = "hmfQ";
    inline constexpr const char* hmfMul3 = "hmfMul3";
    inline constexpr const char* hfGain = "hfGain";
    inline constexpr const char* hfFreq = "hfFreq";
    inline constexpr const char* hfBell = "hfBell";
    inline constexpr const char* eqIn = "eqIn";
    inline constexpr const char* phaseRev = "phaseRev";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* analog = "analog";
} // namespace ids

enum Flavour { kGainDependentQ = 0, kConstantQ };
enum MeterSlot { kMeterOutL = 0, kMeterOutR };

inline constexpr float kHpfMin = 15.0f, kHpfMax = 350.0f, kLpfMin = 3000.0f, kLpfMax = 24000.0f;
} // namespace ofx::consoleeq
