// Parameter ids of Officina Diode Compressor. Stable: never rename them after a release.
#pragma once

namespace ofx::diodecompressor
{
namespace ids
{
    inline constexpr const char* input = "input";
    inline constexpr const char* compress = "compress";
    inline constexpr const char* ratio = "ratio";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* releaseComp = "releaseComp";
    inline constexpr const char* limit = "limit";
    inline constexpr const char* limitLevel = "limitLevel";
    inline constexpr const char* releaseLimit = "releaseLimit";
    inline constexpr const char* deEss = "deEss";
    inline constexpr const char* analog = "analog";
    inline constexpr const char* output = "output";
    inline constexpr const char* mix = "mix";
} // namespace ids

enum P
{
    pInput = 0, pCompress, pRatio, pAttack, pReleaseComp, pLimit, pLimitLevel, pReleaseLimit, pDeEss, pAnalog,
    pOutput, pMix, kNumParams
};

inline constexpr const char* kIds[kNumParams] = {
    ids::input, ids::compress, ids::ratio, ids::attack, ids::releaseComp, ids::limit, ids::limitLevel,
    ids::releaseLimit, ids::deEss, ids::analog, ids::output, ids::mix
};

enum DeEss { kDeEssOff = 0, k4k, k6k, k8k, k10k };
} // namespace ofx::diodecompressor
