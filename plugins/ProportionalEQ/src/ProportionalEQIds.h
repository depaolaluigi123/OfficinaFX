// Parameter ids of Officina Proportional EQ. Stable: never change them after a release.
#pragma once

namespace ofx::proportionaleq
{
namespace ids
{
    inline constexpr const char* layout = "layout";
    inline constexpr const char* stepped = "stepped";
    inline constexpr const char* bandLimit = "bandLimit";
    inline constexpr const char* polarity = "polarity";
    inline constexpr const char* analog = "analog";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* inOn = "inOn";

    // 3-band layout
    inline constexpr const char* lf3Freq = "lf3Freq";
    inline constexpr const char* lf3Gain = "lf3Gain";
    inline constexpr const char* lf3Peak = "lf3Peak";
    inline constexpr const char* mf3Freq = "mf3Freq";
    inline constexpr const char* mf3Gain = "mf3Gain";
    inline constexpr const char* hf3Freq = "hf3Freq";
    inline constexpr const char* hf3Gain = "hf3Gain";
    inline constexpr const char* hf3Peak = "hf3Peak";

    // 4-band layout
    inline constexpr const char* lf4Freq = "lf4Freq";
    inline constexpr const char* lf4Gain = "lf4Gain";
    inline constexpr const char* lf4Peak = "lf4Peak";
    inline constexpr const char* lmf4Freq = "lmf4Freq";
    inline constexpr const char* lmf4Gain = "lmf4Gain";
    inline constexpr const char* hmf4Freq = "hmf4Freq";
    inline constexpr const char* hmf4Gain = "hmf4Gain";
    inline constexpr const char* hf4Freq = "hf4Freq";
    inline constexpr const char* hf4Gain = "hf4Gain";
    inline constexpr const char* hf4Peak = "hf4Peak";

    // 10-band graphic layout
    inline constexpr const char* gr[10] = { "gr1", "gr2", "gr3", "gr4", "gr5", "gr6", "gr7", "gr8", "gr9", "gr10" };
} // namespace ids

enum Layout { kThreeBand = 0, kFourBand, kGraphic };
enum MeterSlot { kMeterOutL = 0, kMeterOutR };
} // namespace ofx::proportionaleq
