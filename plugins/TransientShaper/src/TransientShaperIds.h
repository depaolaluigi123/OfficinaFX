// Parameter ids of Officina Transient Shaper. Stable: never rename them after a release.
#pragma once

namespace ofx::transientshaper::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* attack = "attack";
inline constexpr const char* attackSens = "attackSens";
inline constexpr const char* attackDuration = "attackDuration";
inline constexpr const char* attackShape = "attackShape";
inline constexpr const char* sustain = "sustain";
inline constexpr const char* sustainSens = "sustainSens";
inline constexpr const char* sustainDuration = "sustainDuration";
inline constexpr const char* sustainShape = "sustainShape";
inline constexpr const char* xover[3] = { "xover1", "xover2", "xover3" };
inline constexpr const char* bandOn[4] = { "bandOn1", "bandOn2", "bandOn3", "bandOn4" };
inline constexpr const char* bandAttack[4] = { "bandAttack1", "bandAttack2", "bandAttack3", "bandAttack4" };
inline constexpr const char* bandSustain[4] = { "bandSustain1", "bandSustain2", "bandSustain3", "bandSustain4" };
inline constexpr const char* guard = "guard";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* listen = "listen";
} // namespace ofx::transientshaper::ids

namespace ofx::transientshaper
{
/** Meter slots (dB). */
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterAttackGain,  ///< largest |attack gain| in the block
    kMeterSustainGain  ///< largest |sustain gain| in the block
};

enum Mode { kWide = 0, kMultiband };
enum Shape { kSharp = 0, kMedium, kSoft };
enum Guard { kGuardOff = 0, kGuardClip, kGuardLimit };
enum Listen { kListenOff = 0, kListenAttack, kListenSustain };
} // namespace ofx::transientshaper
