// Parameter ids of Officina VCA Compressor. Stable: never rename them after a release.
#pragma once

namespace ofx::vcacompressor
{
namespace ids
{
    inline constexpr const char* model = "model";
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* ratio = "ratio";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* autoRelease = "autoRelease";
    inline constexpr const char* knee = "knee";
    inline constexpr const char* detectorTopology = "detectorTopology";
    inline constexpr const char* scHpf = "scHpf";
    inline constexpr const char* scTilt = "thrust";
    inline constexpr const char* linkMode = "linkMode";
    inline constexpr const char* makeup = "makeup";
    inline constexpr const char* autoMakeup = "autoMakeup";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* analog = "analog";
    inline constexpr const char* outGain = "outGain";
} // namespace ids

/** Parameter indices, in the order of kIds. */
enum P
{
    pModel = 0, pThreshold, pRatio, pAttack, pRelease, pAutoRelease, pKnee, pTopology, pScHpf, pScTilt,
    pLink, pMakeup, pAutoMakeup, pMix, pAnalog, pOutGain, kNumParams
};

inline constexpr const char* kIds[kNumParams] = {
    ids::model, ids::threshold, ids::ratio, ids::attack, ids::release, ids::autoRelease, ids::knee,
    ids::detectorTopology, ids::scHpf, ids::scTilt, ids::linkMode, ids::makeup, ids::autoMakeup, ids::mix,
    ids::analog, ids::outGain
};

enum Model { kModelStepped = 0, kModelPeak, kModelRms };
enum Knee { kHard = 0, kMedium, kSoft };
enum Topology { kFeedForward = 0, kFeedback };
enum Link { kStereo = 0, kDual, kMidSide };
} // namespace ofx::vcacompressor
