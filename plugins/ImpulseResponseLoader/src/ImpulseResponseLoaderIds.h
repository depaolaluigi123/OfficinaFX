// Officina Impulse Response Loader - parameter ids. They are stored in sessions: never rename them after a release.
#pragma once

namespace ofx::impulseresponseloader
{
namespace ids
{
    inline constexpr const char* sourceA = "sourceA";
    inline constexpr const char* sourceB = "sourceB";
    inline constexpr const char* crossfadeAB = "crossfadeAB";
    inline constexpr const char* irFormat = "irFormat";
    inline constexpr const char* inGain = "inGain";
    inline constexpr const char* preDelay = "preDelay";
    inline constexpr const char* irStart = "irStart";
    inline constexpr const char* irLength = "irLength";
    inline constexpr const char* stretch = "stretch";
    inline constexpr const char* reverse = "reverse";
    inline constexpr const char* normalize = "normalize";
    inline constexpr const char* phaseInvL = "phaseInvL";
    inline constexpr const char* phaseInvR = "phaseInvR";
    inline constexpr const char* lowFreq = "lowFreq";
    inline constexpr const char* lowGain = "lowGain";
    inline constexpr const char* lowQ = "lowQ";
    inline constexpr const char* midFreq = "midFreq";
    inline constexpr const char* midGain = "midGain";
    inline constexpr const char* midQ = "midQ";
    inline constexpr const char* highFreq = "highFreq";
    inline constexpr const char* highGain = "highGain";
    inline constexpr const char* highQ = "highQ";
    inline constexpr const char* delayL = "delayL";
    inline constexpr const char* delayR = "delayR";
    inline constexpr const char* lowCut = "lowCut";
    inline constexpr const char* highCut = "highCut";
    inline constexpr const char* dryGain = "dryGain";
    inline constexpr const char* wetGain = "wetGain";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* outGain = "outGain";
} // namespace ids

/** Where the impulse response of a slot comes from (choice parameter `sourceA` / `sourceB`). */
enum Source
{
    kSourceNone = 0,
    kSourceFile,
    kSourceSmallRoom,
    kSourceLargeHall,
    kSourcePlate,
    kSourceCab1x12,
    kSourceCab4x12,
    kSourceCab2x10,
    kNumSources
};

enum IrFormat
{
    kFormatAuto = 0,
    kFormatMono,
    kFormatStereo,
    kFormatTrueStereo
};

enum SlotStatus
{
    kStatusEmpty = 0, ///< nothing selected
    kStatusLoading,
    kStatusOk,
    kStatusMissing,    ///< the file does not exist (any more)
    kStatusUnreadable  ///< the file exists but cannot be decoded
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};

inline constexpr int kMaxIrSamples = 1 << 19; ///< longer impulse responses are truncated (with a fade-out)
} // namespace ofx::impulseresponseloader
