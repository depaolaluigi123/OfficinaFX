// Officina Tremolo Vibrato Pan - parameter ids. These are stored in sessions: never rename them after a release.
#pragma once

namespace ofx::tremolovibratopan
{
namespace ids
{
    inline constexpr const char* rate = "rate";
    inline constexpr const char* sync = "sync";
    inline constexpr const char* waveform = "waveform";
    inline constexpr const char* amOn = "amOn";
    inline constexpr const char* amDepth = "amDepth";
    inline constexpr const char* amPhase = "amPhase";
    inline constexpr const char* fmOn = "fmOn";
    inline constexpr const char* fmDepth = "fmDepth";
    inline constexpr const char* fmPhase = "fmPhase";
    inline constexpr const char* panOn = "panOn";
    inline constexpr const char* panRange = "panRange";
    inline constexpr const char* panCenter = "panCenter";
    inline constexpr const char* xFactor = "xFactor";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* mono = "mono";
} // namespace ids

enum Waveform { kSine = 0, kTriangle, kSquare, kSaw, kSampleHold, kSmoothRandom };

enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::tremolovibratopan
