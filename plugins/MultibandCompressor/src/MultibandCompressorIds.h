// Parameter ids of Officina Multiband Compressor. Stable: never rename them after a release.
#pragma once

namespace ofx::multibandcompressor::ids
{
inline constexpr const char* bands = "bands";
inline constexpr const char* xoverMode = "xoverMode";
inline constexpr const char* xover[5] = { "xover1", "xover2", "xover3", "xover4", "xover5" };
inline constexpr const char* knee = "knee";
inline constexpr const char* releaseMode = "releaseMode";
inline constexpr const char* character = "character";
inline constexpr const char* scSource = "scSource";
inline constexpr const char* lookahead = "lookahead";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* mix = "mix";

// per band k = 1..6 (array index k - 1)
inline constexpr const char* thr[6] = { "thr1", "thr2", "thr3", "thr4", "thr5", "thr6" };
inline constexpr const char* range[6] = { "range1", "range2", "range3", "range4", "range5", "range6" };
inline constexpr const char* ratio[6] = { "ratio1", "ratio2", "ratio3", "ratio4", "ratio5", "ratio6" };
inline constexpr const char* attack[6] = { "attack1", "attack2", "attack3", "attack4", "attack5", "attack6" };
inline constexpr const char* release[6] = { "release1", "release2", "release3", "release4", "release5", "release6" };
inline constexpr const char* gain[6] = { "gain1", "gain2", "gain3", "gain4", "gain5", "gain6" };
inline constexpr const char* solo[6] = { "solo1", "solo2", "solo3", "solo4", "solo5", "solo6" };
inline constexpr const char* bypass[6] = { "bypass1", "bypass2", "bypass3", "bypass4", "bypass5", "bypass6" };
inline constexpr const char* mute[6] = { "mute1", "mute2", "mute3", "mute4", "mute5", "mute6" };
inline constexpr const char* sc[6] = { "sc1", "sc2", "sc3", "sc4", "sc5", "sc6" };

// floating dynamic bands d = 1..2 (array index d - 1)
inline constexpr const char* dynOn[2] = { "dyn1On", "dyn2On" };
inline constexpr const char* dynFreq[2] = { "dyn1Freq", "dyn2Freq" };
inline constexpr const char* dynQ[2] = { "dyn1Q", "dyn2Q" };
inline constexpr const char* dynThr[2] = { "dyn1Thr", "dyn2Thr" };
inline constexpr const char* dynRange[2] = { "dyn1Range", "dyn2Range" };
inline constexpr const char* dynAttack[2] = { "dyn1Attack", "dyn2Attack" };
inline constexpr const char* dynRelease[2] = { "dyn1Release", "dyn2Release" };
inline constexpr const char* dynGain[2] = { "dyn1Gain", "dyn2Gain" };
inline constexpr const char* dynSolo[2] = { "dyn1Solo", "dyn2Solo" };
} // namespace ofx::multibandcompressor::ids

namespace ofx::multibandcompressor
{
constexpr int kMaxBands = 6;
constexpr int kNumDyn = 2;

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterBand0,                 ///< 6 slots: |gain change| of each crossover band, dB
    kMeterDyn0 = kMeterBand0 + kMaxBands ///< 2 slots: |gain change| of each dynamic band, dB
};

enum XoverMode { kMinimumPhase = 0, kLinearPhase };
enum ReleaseMode { kManual = 0, kAuto };
enum Character { kClean = 0, kSmooth };
enum ScSource { kInternal = 0, kExternal };
enum ScListen { kScWide = 0, kScBand };
} // namespace ofx::multibandcompressor
