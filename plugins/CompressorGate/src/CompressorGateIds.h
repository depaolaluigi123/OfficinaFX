// Officina Compressor Gate - parameter ids. These are stable: never change them after a release.
#pragma once

namespace ofx::compressorgate::ids
{
inline constexpr const char* inGainL = "inGainL";
inline constexpr const char* inGainR = "inGainR";
inline constexpr const char* compOn = "compOn";
inline constexpr const char* threshold = "threshold";
inline constexpr const char* ratio = "ratio";
inline constexpr const char* knee = "knee";
inline constexpr const char* attack = "attack";
inline constexpr const char* release = "release";
inline constexpr const char* autoRelease = "autoRelease";
inline constexpr const char* makeup = "makeup";
inline constexpr const char* autoMakeup = "autoMakeup";
inline constexpr const char* gateOn = "gateOn";
inline constexpr const char* gateMode = "gateMode";
inline constexpr const char* gateOpen = "gateOpen";
inline constexpr const char* gateClose = "gateClose";
inline constexpr const char* gateRange = "gateRange";
inline constexpr const char* expRatio = "expRatio";
inline constexpr const char* gateAttack = "gateAttack";
inline constexpr const char* gateHold = "gateHold";
inline constexpr const char* gateRelease = "gateRelease";
inline constexpr const char* filterMode = "filterMode";
inline constexpr const char* filterType = "filterType";
inline constexpr const char* filterFreq = "filterFreq";
inline constexpr const char* filterQ = "filterQ";
inline constexpr const char* listen = "listen";
inline constexpr const char* scSource = "scSource";
inline constexpr const char* keyMode = "keyMode";
inline constexpr const char* lookahead = "lookahead";
inline constexpr const char* detector = "detector";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* mono = "mono";
} // namespace ofx::compressorgate::ids

namespace ofx::compressorgate
{
/** Meter slots (see ofx::core::MeterSource). Levels in dB; reductions are positive dB. */
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterCompReduction,
    kMeterGateReduction,
    kMeterGateOpen, // 1 = open, 0 = closed
    kMeterDetector
};
} // namespace ofx::compressorgate
