// Officina ADT Sim - parameter ids. These are stored in sessions: never rename them after a release.
#pragma once

#include <string>

namespace ofx::adtsim
{
inline constexpr int kNumVoices = 4;

namespace ids
{
    inline constexpr const char* mode = "mode";
    inline constexpr const char* direct = "direct";
    inline constexpr const char* directGain = "directGain";
    inline constexpr const char* directPan = "directPan";
    inline constexpr const char* eqLow = "eqLow";
    inline constexpr const char* eqHigh = "eqHigh";
    inline constexpr const char* alignDirect = "alignDirect";
    inline constexpr const char* outGain = "outGain";

    // Tape ADT
    inline constexpr const char* adtTime = "adtTime";
    inline constexpr const char* varispeed = "varispeed";
    inline constexpr const char* position = "position";
    inline constexpr const char* lfoOn = "lfoOn";
    inline constexpr const char* lfoRate = "lfoRate";
    inline constexpr const char* lfoSync = "lfoSync";
    inline constexpr const char* lfoShape = "lfoShape";
    inline constexpr const char* lfoRange = "lfoRange";
    inline constexpr const char* flutter = "flutter";
    inline constexpr const char* flutterRate = "flutterRate";
    inline constexpr const char* srcPan = "srcPan";
    inline constexpr const char* srcDrive = "srcDrive";
    inline constexpr const char* srcMute = "srcMute";
    inline constexpr const char* srcPhase = "srcPhase";
    inline constexpr const char* srcLevel = "srcLevel";
    inline constexpr const char* cpyPan = "cpyPan";
    inline constexpr const char* cpyDrive = "cpyDrive";
    inline constexpr const char* cpyMute = "cpyMute";
    inline constexpr const char* cpyPhase = "cpyPhase";
    inline constexpr const char* cpyLevel = "cpyLevel";
    inline constexpr const char* mono = "mono";

    // per voice: base name + index (1-based): "on1", "gain2", "detune3" ...
    inline std::string indexed (const char* base, int k) { return std::string (base) + std::to_string (k); }
    inline std::string on (int k) { return indexed ("on", k); }
    inline std::string gain (int k) { return indexed ("gain", k); }
    inline std::string pan (int k) { return indexed ("pan", k); }
    inline std::string delay (int k) { return indexed ("delay", k); }
    inline std::string detune (int k) { return indexed ("detune", k); }
    inline std::string depth (int k) { return indexed ("depth", k); }
    inline std::string rate (int k) { return indexed ("rate", k); }
    inline std::string feedback (int k) { return indexed ("feedback", k); }
    inline std::string octave (int k) { return indexed ("octave", k); }
} // namespace ids

enum Mode { kVoices = 0, kTapeDouble };
enum Position { kBehind = 0, kInFront };
enum Octave { kOctaveDown = 0, kOctaveSame, kOctaveUp };
enum LfoShapeChoice { kShapeSine = 0, kShapeTriangle, kShapeSmooth, kShapeSampleHold };

enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::adtsim
