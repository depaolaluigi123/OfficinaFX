// Officina Neural Amp - parameter ids and state property names (stored in sessions: never rename them). GPLv3.
#pragma once

namespace ofx::neuralAmp
{
namespace ids
{
    inline constexpr const char* gateOn = "gateOn";
    inline constexpr const char* gateThreshold = "gateThreshold";
    inline constexpr const char* compOn = "compOn";
    inline constexpr const char* compThreshold = "compThreshold";
    inline constexpr const char* compLevel = "compLevel";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* eqOn = "eqOn";
    inline constexpr const char* bass = "bass";
    inline constexpr const char* mid = "mid";
    inline constexpr const char* treble = "treble";
    inline constexpr const char* level = "level";
    inline constexpr const char* reverb = "reverb";
    inline constexpr const char* reverbType = "reverbType";
} // namespace ids

// files: properties of the state tree, saved with the session, not touched by presets
inline constexpr const char* kNamPathProperty = "namPath";
inline constexpr const char* kIrPathProperty = "irPath";

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::neuralAmp
