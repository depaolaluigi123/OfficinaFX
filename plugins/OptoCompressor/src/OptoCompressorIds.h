// Parameter ids of Officina Opto Compressor. Stable: never rename them after a release.
#pragma once

namespace ofx::optocompressor
{
namespace ids
{
    inline constexpr const char* peakReduction = "peakReduction";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* mode = "mode";
    inline constexpr const char* cell = "cell";
    inline constexpr const char* hfEmphasis = "hfEmphasis";
    inline constexpr const char* analog = "analog";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* vuMode = "vuMode";
} // namespace ids

enum P { pPeakReduction = 0, pGain, pMode, pCell, pHf, pAnalog, pMix, pOutGain, pVuMode, kNumParams };

inline constexpr const char* kIds[kNumParams] = { ids::peakReduction, ids::gain, ids::mode, ids::cell,
                                                  ids::hfEmphasis, ids::analog, ids::mix, ids::outGain, ids::vuMode };

enum Mode { kCompress = 0, kLimit };
enum Cell { kCellA = 0, kCellB };
enum VuMode { kVuGr = 0, kVuIn, kVuOut };
} // namespace ofx::optocompressor
