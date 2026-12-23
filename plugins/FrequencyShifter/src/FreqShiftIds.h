// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::fshift::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* frequency = "frequency";
inline constexpr const char* fine = "fine";
inline constexpr const char* spread = "spread";
inline constexpr const char* feedback = "feedback";
inline constexpr const char* delayTime = "delayTime";
inline constexpr const char* sync = "sync";
inline constexpr const char* division = "division";
inline constexpr const char* lfoRate = "lfoRate";
inline constexpr const char* lfoDepth = "lfoDepth";
inline constexpr const char* waveform = "waveform";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
} // namespace ofx::fshift::ids

namespace ofx::fshift
{
/** Indices of the `mode` choice. */
enum Mode
{
    kShift = 0,
    kRing,
    kNumModes
};

/** Indices of the `waveform` choice (ring modulator carrier). */
enum Waveform
{
    kSine = 0,
    kTriangle,
    kSquare,
    kNumWaveforms
};

inline constexpr float kFrequencyMax = 5000.0f; ///< Hz, the range of `frequency` is -5000..+5000
inline constexpr float kFineMax = 10.0f;        ///< Hz
inline constexpr float kDelayMaxMs = 500.0f;    ///< range of `delayTime`
inline constexpr float kSyncDelayMaxMs = 2000.0f; ///< longest delay a tempo-synced division can ask for
inline constexpr int kNumDivisions = 6 * 3;     ///< 1/32 .. 1/1, each straight, dotted, triplet
inline constexpr int kDefaultDivision = 2 * 3;  ///< 1/8 straight

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::fshift
