// Parameter ids of Officina Smooth Compressor. Stable: never rename them after a release.
#pragma once

namespace ofx::smoothcompressor
{
namespace ids
{
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* ratio = "ratio";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* autoRelease = "autoRelease";
    inline constexpr const char* releaseSync = "releaseSync";
    inline constexpr const char* punch = "punch";
    inline constexpr const char* character = "character";
    inline constexpr const char* tone = "tone";
    inline constexpr const char* limiter = "limiter";
    inline constexpr const char* makeup = "makeup";
    inline constexpr const char* autoMakeup = "autoMakeup";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* analog = "analog";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* simple = "simple";
} // namespace ids

enum P
{
    pThreshold = 0, pRatio, pAttack, pRelease, pAutoRelease, pSync, pPunch, pCharacter, pTone, pLimiter, pMakeup,
    pAutoMakeup, pMix, pAnalog, pOutGain, pSimple, kNumParams
};

inline constexpr const char* kIds[kNumParams] = {
    ids::threshold, ids::ratio, ids::attack, ids::release, ids::autoRelease, ids::releaseSync, ids::punch,
    ids::character, ids::tone, ids::limiter, ids::makeup, ids::autoMakeup, ids::mix, ids::analog, ids::outGain,
    ids::simple
};

enum Character { kElectro = 0, kOptoChar };
enum Tone { kWarm = 0, kSmooth };
} // namespace ofx::smoothcompressor
