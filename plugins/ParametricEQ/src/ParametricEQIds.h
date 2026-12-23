// Parameter ids of Officina Parametric EQ. They are stored in sessions: never rename them.
#pragma once

#include <array>
#include <string>

namespace ofx::parametriceq
{
inline constexpr int kNumBands = 24;
inline constexpr int kMaxSections = 8; ///< 2nd-order sections of one band (96 dB/oct cut = 8)

/** Per-band parameters. The host-visible id of band k (1..24) is "<name><k>", e.g. "freq7". */
enum BandParam
{
    bpOn = 0,
    bpType,
    bpFreq,
    bpGain,
    bpQ,
    bpSlope,
    bpPlace,
    bpDyn,
    bpDynThr,
    bpDynRange,
    bpDynAttack,
    bpDynRelease,
    kNumBandParams
};

enum BandType
{
    kBell = 0,
    kLowShelf,
    kHighShelf,
    kLowCut,
    kHighCut,
    kNotch,
    kBandPass,
    kTiltShelf,
    kAllPass,
    kNumBandTypes
};

enum Placement
{
    kStereo = 0,
    kLeft,
    kRight,
    kMid,
    kSide
};

enum PhaseMode
{
    kZeroLatency = 0,
    kNatural,
    kLinear
};

enum Character
{
    kClean = 0,
    kSubtle,
    kWarm
};

namespace ids
{
    inline constexpr const char* phaseMode = "phaseMode";
    inline constexpr const char* linearQuality = "linearQuality";
    inline constexpr const char* inGain = "inGain";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* autoGain = "autoGain";
    inline constexpr const char* gainScale = "gainScale";
    inline constexpr const char* analyzer = "analyzer";
    inline constexpr const char* analyzerSpeed = "analyzerSpeed";
    inline constexpr const char* analyzerRange = "analyzerRange";
    inline constexpr const char* abState = "abState";
    inline constexpr const char* character = "character";
    inline constexpr const char* outPan = "outPan";
    inline constexpr const char* phaseInvL = "phaseInvL";
    inline constexpr const char* phaseInvR = "phaseInvR";

    inline const char* bandParamName (int param)
    {
        static const char* const names[kNumBandParams]
            = { "on", "type", "freq", "gain", "q", "slope", "place", "dyn", "dynThr", "dynRange", "dynAttack", "dynRelease" };
        return names[param];
    }

    /** Stable id of a band parameter (band0 = 0..23). The returned pointer stays valid for the whole run. */
    inline const char* band (int band0, int param)
    {
        static const auto table = [] {
            std::array<std::string, (size_t) kNumBands * kNumBandParams> t;
            for (int b = 0; b < kNumBands; ++b)
                for (int p = 0; p < kNumBandParams; ++p)
                    t[(size_t) (b * kNumBandParams + p)] = std::string (bandParamName (p)) + std::to_string (b + 1);
            return t;
        }();
        return table[(size_t) (band0 * kNumBandParams + param)].c_str();
    }
} // namespace ids

/** Meter slots (see ofx::core::MeterSource). Levels in dB. */
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterAutoGain ///< current auto-gain compensation in dB (set(), not held)
};
} // namespace ofx::parametriceq
