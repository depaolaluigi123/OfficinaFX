// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::pitchcorrection::ids
{
inline constexpr const char* key = "key";
inline constexpr const char* scale = "scale";
inline constexpr const char* speed = "speed";
inline constexpr const char* amount = "amount";
inline constexpr const char* humanize = "humanize";
inline constexpr const char* vibrato = "vibrato";
inline constexpr const char* range = "range";
inline constexpr const char* formant = "formant";
inline constexpr const char* transpose = "transpose";
inline constexpr const char* reference = "reference";
inline constexpr const char* midi = "midi";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* custom[12] = { "custom0", "custom1", "custom2", "custom3", "custom4", "custom5",
                                            "custom6", "custom7", "custom8", "custom9", "custom10", "custom11" };
} // namespace ofx::pitchcorrection::ids

namespace ofx::pitchcorrection
{
enum Scale
{
    kChromatic = 0,
    kMajor,
    kNaturalMinor,
    kHarmonicMinor,
    kMelodicMinor,
    kMajorPentatonic,
    kMinorPentatonic,
    kBlues,
    kCustom,
    kNumScales
};

enum Range
{
    kLowVoice = 0,
    kMidVoice,
    kHighVoice,
    kInstrument,
    kNumRanges
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::pitchcorrection
