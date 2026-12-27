// Officina Delay - parameter ids. These are stored in sessions: never rename them after a release.
#pragma once

#include <string>

namespace ofx::delay
{
inline constexpr int kNumTaps = 6;
inline constexpr int kNumBands = 3;

namespace ids
{
    inline constexpr const char* engine = "engine";
    inline constexpr const char* time = "time";
    inline constexpr const char* sync = "sync";
    inline constexpr const char* feedback = "feedback";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* hiPass = "hiPass";
    inline constexpr const char* loPass = "loPass";
    inline constexpr const char* character = "character";
    inline constexpr const char* modRate = "modRate";
    inline constexpr const char* modDepth = "modDepth";
    inline constexpr const char* width = "width";
    inline constexpr const char* phaseL = "phaseL";
    inline constexpr const char* phaseR = "phaseR";
    inline constexpr const char* freeze = "freeze";
    inline constexpr const char* duck = "duck";
    inline constexpr const char* duckRelease = "duckRelease";
    inline constexpr const char* offset = "offset";
    inline constexpr const char* snap = "snap";
    inline constexpr const char* fbTapTime = "fbTapTime";
    inline constexpr const char* fbTapSync = "fbTapSync";
    inline constexpr const char* fbTapGain = "fbTapGain";
    inline constexpr const char* fbTapPan = "fbTapPan";
    inline constexpr const char* fbTapFilter = "fbTapFilter";
    inline constexpr const char* fbTapFreq = "fbTapFreq";
    inline constexpr const char* fbSource = "fbSource";
    inline constexpr const char* split1 = "split1";
    inline constexpr const char* split2 = "split2";
    inline constexpr const char* mono = "mono";
    inline constexpr const char* reverse = "reverse";

    // per tap / per band parameters: id = base name + index (1-based), e.g. "tapTime3", "bandMute2"
    inline std::string indexed (const char* base, int k) { return std::string (base) + std::to_string (k); }
    inline std::string tapOn (int k) { return indexed ("tapOn", k); }
    inline std::string tapTime (int k) { return indexed ("tapTime", k); }
    inline std::string tapSync (int k) { return indexed ("tapSync", k); }
    inline std::string tapGain (int k) { return indexed ("tapGain", k); }
    inline std::string tapPan (int k) { return indexed ("tapPan", k); }
    inline std::string tapFilter (int k) { return indexed ("tapFilter", k); }
    inline std::string tapFreq (int k) { return indexed ("tapFreq", k); }
    inline std::string bandMute (int k) { return indexed ("bandMute", k); }
    inline std::string bandTime (int k) { return indexed ("bandTime", k); }
    inline std::string bandSync (int k) { return indexed ("bandSync", k); }
    inline std::string bandFeedback (int k) { return indexed ("bandFeedback", k); }
    inline std::string bandGain (int k) { return indexed ("bandGain", k); }
    inline std::string bandCross (int k) { return indexed ("bandCross", k); }
    inline std::string bandModRate (int k) { return indexed ("bandModRate", k); }
    inline std::string bandModDepth (int k) { return indexed ("bandModDepth", k); }
} // namespace ids

enum EngineMode { kSingle = 0, kPingPong, kMultiTap, kMultiband };
enum Character { kDigital = 0, kAnalog, kTape, kLoFi };
enum TapFilter { kFilterOff = 0, kFilterLp, kFilterHp, kFilterBp };

/** Meter slots (ofx::core::MeterSource), levels in dB. */
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR, kMeterDuck };
} // namespace ofx::delay

