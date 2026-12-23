// Parameter ids of Officina Sibilance Reducer. Stable: never rename them after a release.
#pragma once

namespace ofx::sibilancereducer::ids
{
inline constexpr const char* detLow = "detLow";
inline constexpr const char* detHigh = "detHigh";
inline constexpr const char* suppLow = "suppLow";
inline constexpr const char* suppHigh = "suppHigh";
inline constexpr const char* linkBands = "linkBands";
inline constexpr const char* mode = "mode";
inline constexpr const char* filterShape = "filterShape";
inline constexpr const char* threshold = "threshold";
inline constexpr const char* autoThreshold = "autoThreshold";
inline constexpr const char* ratio = "ratio";
inline constexpr const char* range = "range";
inline constexpr const char* attack = "attack";
inline constexpr const char* release = "release";
inline constexpr const char* lookahead = "lookahead";
inline constexpr const char* listen = "listen";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::sibilancereducer::ids

namespace ofx::sibilancereducer
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterReduction, ///< dB, positive
    kMeterDetector   ///< dB (relative to broadband when autoThreshold is on)
};

enum Mode { kSplit = 0, kWide };
enum FilterShape { kBand = 0, kHighShelf };
enum Listen { kListenOff = 0, kListenDetector, kListenRemoved };
} // namespace ofx::sibilancereducer
