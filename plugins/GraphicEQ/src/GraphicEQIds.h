// Parameter ids of Officina Graphic EQ. They are stored in sessions: never rename them.
#pragma once

namespace ofx::graphiceq
{
inline constexpr int kMaxBands = 31;
inline constexpr int kNumSets = 2; ///< 0 = Left / Mid, 1 = Right / Side

/** Selectable numbers of bands: the choices of the `bands` parameter. Only append new ones. */
inline constexpr int kNumCounts = 12;
inline constexpr int kCounts[kNumCounts] = { 4, 5, 6, 7, 8, 10, 12, 15, 20, 24, 30, 31 };
/** 30 bands: what the plugin had before `bands` existed, so that older sessions do not change. */
inline constexpr int kDefaultCountIndex = 10;

/** Selectable ranges (+- dB): the choices of the `range` parameter. Only append new ones. */
inline constexpr int kNumRanges = 7;
inline constexpr int kRangesDb[kNumRanges] = { 12, 18, 24, 30, 36, 42, 48 };

/** ISO 1/3-octave centre frequencies, 25 Hz ... 20 kHz: the default frequencies of the 30 bands. */
inline constexpr double kCentres[30] = { 25.0,   31.5,   40.0,   50.0,   63.0,   80.0,    100.0,   125.0,
                                                160.0,  200.0,  250.0,  315.0,  400.0,  500.0,   630.0,   800.0,
                                                1000.0, 1250.0, 1600.0, 2000.0, 2500.0, 3150.0,  4000.0,  5000.0,
                                                6300.0, 8000.0, 10000.0, 12500.0, 16000.0, 20000.0 };

enum LinkMode
{
    kLinked = 0,
    kLeftRight,
    kMidSide
};

enum QMode
{
    kConstantQ = 0,
    kProportionalQ
};

namespace ids
{
    inline constexpr const char* linkMode = "linkMode";
    inline constexpr const char* range = "range";
    inline constexpr const char* qMode = "qMode";
    inline constexpr const char* q = "q";
    inline constexpr const char* scale = "scale";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* flatten = "flatten";
    inline constexpr const char* hpf = "hpf";
    inline constexpr const char* lpf = "lpf";

    inline constexpr const char* bands = "bands";

    /** "band<k>" (set 0, Left / Mid) or "bandR<k>" (set 1, Right / Side), k = 1..31. */
    const char* band (int band0, int set) noexcept;
    /** "freq<k>", k = 1..31: frequency of the band, common to the two sets. */
    const char* freq (int band0) noexcept;
} // namespace ids

inline constexpr float kHpfMin = 10.0f, kHpfMax = 500.0f; ///< hpf at its minimum means Off
inline constexpr float kLpfMin = 2000.0f, kLpfMax = 22000.0f; ///< lpf at its maximum means Off
inline constexpr float kFreqAuto = 19.0f, kFreqMax = 20000.0f; ///< freq<k> at its minimum means Auto
inline constexpr float kFreqMin = 19.5f;                       ///< lowest frequency that is not Auto
inline constexpr float kQDefault = 3.0f;
} // namespace ofx::graphiceq
