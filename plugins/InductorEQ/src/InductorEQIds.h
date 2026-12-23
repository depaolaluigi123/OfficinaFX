// Parameter ids of Officina Inductor EQ. Stable: never change them after a release.
#pragma once

namespace ofx::inductoreq
{
namespace ids
{
    inline constexpr const char* model = "model";
    inline constexpr const char* preampDrive = "preampDrive";
    inline constexpr const char* preampOn = "preampOn";
    inline constexpr const char* phase = "phase";
    inline constexpr const char* inGain = "inGain";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* noise = "noise";

    // Three-band
    inline constexpr const char* hpf3 = "hpf3";
    inline constexpr const char* lf3Freq = "lf3Freq";
    inline constexpr const char* lf3Gain = "lf3Gain";
    inline constexpr const char* mf3Freq = "mf3Freq";
    inline constexpr const char* mf3Gain = "mf3Gain";
    inline constexpr const char* hf3Gain = "hf3Gain";

    // Four-band
    inline constexpr const char* hpf4 = "hpf4";
    inline constexpr const char* lf4Freq = "lf4Freq";
    inline constexpr const char* lf4Gain = "lf4Gain";
    inline constexpr const char* lmf4Freq = "lmf4Freq";
    inline constexpr const char* lmf4Gain = "lmf4Gain";
    inline constexpr const char* lmf4HiQ = "lmf4HiQ";
    inline constexpr const char* hmf4Freq = "hmf4Freq";
    inline constexpr const char* hmf4Gain = "hmf4Gain";
    inline constexpr const char* hmf4HiQ = "hmf4HiQ";
    inline constexpr const char* hf4Gain = "hf4Gain";
    inline constexpr const char* lpf4 = "lpf4";

    // Mastering (b = bass, t = treble, x = top)
    inline constexpr const char* stereoMode = "stereoMode";
    inline constexpr const char* mbFreq = "mbFreq";
    inline constexpr const char* mbGain = "mbGain";
    inline constexpr const char* mbGainB = "mbGainB";
    inline constexpr const char* mbWidth = "mbWidth";
    inline constexpr const char* mbBell = "mbBell";
    inline constexpr const char* mtFreq = "mtFreq";
    inline constexpr const char* mtGain = "mtGain";
    inline constexpr const char* mtGainB = "mtGainB";
    inline constexpr const char* mtWidth = "mtWidth";
    inline constexpr const char* mtBell = "mtBell";
    inline constexpr const char* mxFreq = "mxFreq";
    inline constexpr const char* mxGain = "mxGain";
    inline constexpr const char* mxGainB = "mxGainB";
    inline constexpr const char* mxWidth = "mxWidth";
    inline constexpr const char* mxBell = "mxBell";

    // Tube shelf
    inline constexpr const char* tlFreq = "tlFreq";
    inline constexpr const char* tlBoost = "tlBoost";
    inline constexpr const char* tlCut = "tlCut";
    inline constexpr const char* tmFreq = "tmFreq";
    inline constexpr const char* tmGain = "tmGain";
    inline constexpr const char* thFreq = "thFreq";
    inline constexpr const char* thGain = "thGain";
} // namespace ids

enum Model { kThreeBand = 0, kFourBand, kMastering, kTubeShelf };
enum StereoMode { kLinked = 0, kLeftRight, kMidSide };
enum Width { kNarrow = 0, kMedium, kWide };
enum MeterSlot { kMeterOutL = 0, kMeterOutR };
} // namespace ofx::inductoreq
