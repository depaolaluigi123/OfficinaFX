// Officina Delay - parameter ids. These are stored in sessions: never rename them after a release.
#pragma once

#include <string>

namespace ofx::delay
{
inline constexpr int kNumTaps = 6;
inline constexpr int kNumBands = 3;
inline constexpr int kNumHeads = 4;            ///< playback heads of tape and drum (the oil can uses two)
inline constexpr int kNumSurfaceSegments = 96; ///< magnetic surface of the machine engines, for the editor
inline constexpr double kLastHeadPos = 0.75;   ///< last playback head, in turns from the (long) record head
inline constexpr double kShortRecordPos = 0.375; ///< short record head of tape and drum: half way to the last playback head
inline constexpr double kErasePos = 0.9;     ///< erase head of the drum (and where the tape is blank again)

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
    inline constexpr const char* diffusion = "diffusion";
    inline constexpr const char* modOn = "modOn";
    inline constexpr const char* modMono = "modMono";
    inline constexpr const char* drumRecord = "drumRecord"; // tape and drum share it, like headLevel and headPan

    // per tap / per band parameters: id = base name + index (1-based), e.g. "tapTime3", "bandMute2"
    inline std::string indexed (const char* base, int k) { return std::string (base) + std::to_string (k); }
    inline std::string tapOn (int k) { return indexed ("tapOn", k); }
    inline std::string tapTime (int k) { return indexed ("tapTime", k); }
    inline std::string tapSync (int k) { return indexed ("tapSync", k); }
    inline std::string tapGain (int k) { return indexed ("tapGain", k); }
    inline std::string tapPan (int k) { return indexed ("tapPan", k); }
    inline std::string tapFilter (int k) { return indexed ("tapFilter", k); }
    inline std::string tapFreq (int k) { return indexed ("tapFreq", k); }
    inline std::string headOn (int k) { return indexed ("head", k); }
    inline std::string headLevel (int k) { return indexed ("headLevel", k); }
    inline std::string headPan (int k) { return indexed ("headPan", k); }
    inline std::string bandMute (int k) { return indexed ("bandMute", k); }
    inline std::string bandTime (int k) { return indexed ("bandTime", k); }
    inline std::string bandSync (int k) { return indexed ("bandSync", k); }
    inline std::string bandFeedback (int k) { return indexed ("bandFeedback", k); }
    inline std::string bandGain (int k) { return indexed ("bandGain", k); }
    inline std::string bandCross (int k) { return indexed ("bandCross", k); }
    inline std::string bandModRate (int k) { return indexed ("bandModRate", k); }
    inline std::string bandModDepth (int k) { return indexed ("bandModDepth", k); }
} // namespace ids

enum EngineMode { kSingle = 0, kPingPong, kMultiTap, kMultiband, kTapeEcho, kDrumEcho, kDiffuse, kOilCan };
enum Character { kDigital = 0, kAnalog, kTape, kLoFi, kBbd };
enum TapFilter { kFilterOff = 0, kFilterLp, kFilterHp, kFilterBp };
enum DrumRecord { kRecordShort = 0, kRecordLong };

/** Time of tape or drum playback head `head` (0 .. 3) as a share of the way from the long record head to the
    last playback head: 5/8 .. 8/8 from the long record head, 1/8 .. 4/8 from the short one. */
inline constexpr double headShare (int head, int record) noexcept
{
    return (double) (head + (record == kRecordShort ? 1 : 5)) / 8.0;
}

/** The tape, drum and oil can engines: one motor and a row of playback heads. */
inline constexpr bool isMachine (int engine) noexcept { return engine == kTapeEcho || engine == kDrumEcho || engine == kOilCan; }
/** Tape and drum: a short and a long record head, volume and pan for each playback head. */
inline constexpr bool hasRecordHeads (int engine) noexcept { return engine == kTapeEcho || engine == kDrumEcho; }
/** Time of the last playback head (from the long record head) over the set time. The tape and drum heads are at
    1/2, 1, 3/2 and 2 times the set time from the short record head, 5/2 .. 4 from the long one; the oil can ends
    at the set time. */
inline constexpr double lastHeadSpan (int engine) noexcept { return hasRecordHeads (engine) ? 4.0 : 1.0; }
/** Longest time a machine can be set to: the delay lines hold 8 s. */
inline constexpr double kMaxMachineTimeMs = 8000.0;
inline constexpr double machineTimeMs (int engine, double timeMs, int record) noexcept
{
    const double farthest = hasRecordHeads (engine) && record == kRecordShort ? 2.0 : lastHeadSpan (engine);
    return timeMs * farthest < kMaxMachineTimeMs ? timeMs : kMaxMachineTimeMs / farthest;
}
/** Default level of the heads: each one is softer, so that they sound like repeats and not like one blurred echo. */
inline constexpr double kTapeHeadLevel[4] = { 1.0, 0.8, 0.65, 0.5 };
inline constexpr int headsFor (int engine) noexcept { return engine == kOilCan ? 2 : kNumHeads; }

/** Meter slots (ofx::core::MeterSource), levels in dB. */
enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR, kMeterDuck };
} // namespace ofx::delay

