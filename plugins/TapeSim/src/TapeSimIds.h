// Parameter ids of Officina Tape Sim. Stable: never change them after a release (they are stored in sessions).
#pragma once

#include <string>

namespace ofx::tapesim::ids
{
inline constexpr const char* machine = "machine";
inline constexpr const char* speed = "speed";
inline constexpr const char* tapeType = "tapeType";
inline constexpr const char* inputLevel = "inputLevel";
inline constexpr const char* outputLevel = "outputLevel";
inline constexpr const char* linkIO = "linkIO";
inline constexpr const char* bias = "bias";
inline constexpr const char* saturation = "saturation";
inline constexpr const char* headroom = "headroom";
inline constexpr const char* preEmphasis = "preEmphasis";
inline constexpr const char* headBump = "headBump";
inline constexpr const char* hiss = "hiss";
inline constexpr const char* asperity = "asperity";
inline constexpr const char* crosstalk = "crosstalk";
inline constexpr const char* wowDepth = "wowDepth";
inline constexpr const char* wowRate = "wowRate";
inline constexpr const char* flutterDepth = "flutterDepth";
inline constexpr const char* flutterRate = "flutterRate";
inline constexpr const char* motorQuality = "motorQuality";
inline constexpr const char* headQuality = "headQuality";
inline constexpr const char* tapeQuality = "tapeQuality";
inline constexpr const char* outClip = "outClip";

inline constexpr const char* delayMode = "delayMode";
inline constexpr const char* delayTimeL = "delayTimeL";
inline constexpr const char* delayTimeR = "delayTimeR";
inline constexpr const char* delaySync = "delaySync";
inline constexpr const char* delayFeedback = "delayFeedback";
inline constexpr const char* delayHP = "delayHP";
inline constexpr const char* delayLP = "delayLP";
inline constexpr const char* delayWet = "delayWet";

inline std::string headLevel (int k) { return "headLevel" + std::to_string (k); }
inline std::string headPan (int k) { return "headPan" + std::to_string (k); }
inline std::string headDistance (int k) { return "headDistance" + std::to_string (k); }
} // namespace ofx::tapesim::ids

namespace ofx::tapesim
{
inline constexpr int kNumHeads = 4;

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterFlux ///< peak of the (normalised) flux in dB relative to the tape ceiling; 0 dB = ceiling reached
};

enum Machine { kReel2, kReelMulti, kCassette };
enum Speed { kIps1_875, kIps7_5, kIps15, kIps30 };
enum TapeSimType { kLowOutput, kStandard, kHighOutput };
enum PreEmphasis { kNab, kIec };
enum DelayMode { kDelayOff, kSlap, kFeedback, kMultiHead };
} // namespace ofx::tapesim
