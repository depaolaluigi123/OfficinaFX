// Parameter ids of Officina Tube Comp. Stable: never rename them after a release.
#pragma once

namespace ofx::tubecomp
{
namespace ids
{
    inline constexpr const char* inputL = "inputL";
    inline constexpr const char* inputR = "inputR";
    inline constexpr const char* thresholdL = "thresholdL";
    inline constexpr const char* thresholdR = "thresholdR";
    inline constexpr const char* timeConstantL = "timeConstantL";
    inline constexpr const char* timeConstantR = "timeConstantR";
    inline constexpr const char* outputL = "outputL";
    inline constexpr const char* outputR = "outputR";
    inline constexpr const char* link = "link";
    inline constexpr const char* character = "character";
    inline constexpr const char* drive = "drive";
    inline constexpr const char* mix = "mix";
} // namespace ids

enum P
{
    pInputL = 0, pInputR, pThresholdL, pThresholdR, pTimeL, pTimeR, pOutputL, pOutputR, pLink, pCharacter, pDrive, pMix,
    kNumParams
};

inline constexpr const char* kIds[kNumParams] = {
    ids::inputL, ids::inputR, ids::thresholdL, ids::thresholdR, ids::timeConstantL, ids::timeConstantR,
    ids::outputL, ids::outputR, ids::link, ids::character, ids::drive, ids::mix
};

enum Link { kLeftRight = 0, kLinked, kMidSide };
enum Character { kClean = 0, kGlue };
} // namespace ofx::tubecomp
