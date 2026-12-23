// Parameter ids of Officina Drive. Stable: never change them after a release.
#pragma once

#include <string>

namespace ofx::drive::ids
{
inline constexpr const char* bands = "bands";
inline constexpr const char* shape = "shape";
inline constexpr const char* harmonics = "harmonics";
inline constexpr const char* tone = "tone";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* autoGain = "autoGain";
inline std::string crossover (int k) { return "crossover" + std::to_string (k); } // k = 1..3
inline std::string driveK (int k) { return "drive" + std::to_string (k); }        // k = 1..4
inline std::string postK (int k) { return "post" + std::to_string (k); }
} // namespace ofx::drive::ids

namespace ofx::drive
{
inline constexpr int kMaxBands = 4;

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterBand1, ///< peak (dBFS) of the distortion added in band k; 4 consecutive slots
    kMeterBand2,
    kMeterBand3,
    kMeterBand4
};

enum BandMode { kOneBand, kFourBands };
enum Shape { kTube, kTape, kTransistor, kFuzz, kFold, kRectify };
} // namespace ofx::drive
