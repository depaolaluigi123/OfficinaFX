// Parameter ids of Officina FET Compressor. Stable: never rename them after a release.
#pragma once

namespace ofx::fetcompressor
{
namespace ids
{
    inline constexpr const char* input = "input";
    inline constexpr const char* output = "output";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* ratio = "ratio";
    inline constexpr const char* compOff = "compOff";
    inline constexpr const char* revision = "revision";
    inline constexpr const char* analog = "analog";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* meter = "meter";
} // namespace ids

enum P { pInput = 0, pOutput, pAttack, pRelease, pRatio, pCompOff, pRevision, pAnalog, pMix, pMeter, kNumParams };

inline constexpr const char* kIds[kNumParams] = { ids::input, ids::output, ids::attack, ids::release, ids::ratio,
                                                  ids::compOff, ids::revision, ids::analog, ids::mix, ids::meter };

enum Ratio { kR4 = 0, kR8, kR12, kR20, kAll };
enum Revision { kClean = 0, kDirty };
enum MeterMode { kMeterGrMode = 0, kMeterOutMode };
} // namespace ofx::fetcompressor
