// Parameter ids of Officina Limiter. Stable: never rename them after a release.
#pragma once

namespace ofx::limiter::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* threshold = "threshold";
inline constexpr const char* ceiling = "ceiling";
inline constexpr const char* linkFaders = "linkFaders";
inline constexpr const char* release = "release";
inline constexpr const char* autoRelease = "autoRelease";
inline constexpr const char* character = "character";
inline constexpr const char* truePeak = "truePeak";
inline constexpr const char* softKnee = "softKnee";
inline constexpr const char* enhance = "enhance";
inline constexpr const char* autoGain = "autoGain";
inline constexpr const char* ditherBits = "ditherBits";
inline constexpr const char* ditherShape = "ditherShape";
inline constexpr const char* bandsN = "bandsN";
inline constexpr const char* xover[4] = { "xover1", "xover2", "xover3", "xover4" };
inline constexpr const char* bandGain[5] = { "bandGain1", "bandGain2", "bandGain3", "bandGain4", "bandGain5" };
inline constexpr const char* bandRelease[5] = { "bandRelease1", "bandRelease2", "bandRelease3", "bandRelease4",
                                                "bandRelease5" };
inline constexpr const char* bandPriority[5] = { "bandPriority1", "bandPriority2", "bandPriority3", "bandPriority4",
                                                 "bandPriority5" };
inline constexpr const char* bandSolo[5] = { "bandSolo1", "bandSolo2", "bandSolo3", "bandSolo4", "bandSolo5" };
} // namespace ofx::limiter::ids

namespace ofx::limiter
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterReduction, ///< total gain reduction, dB (positive)
    kMeterTruePeak,  ///< true peak of the output, dB
    kMeterBand0      ///< first of 5 per-band reduction slots
};

enum Mode { kSingle = 0, kMultiband };
enum AutoRelease { kAutoOff = 0, kAutoSmooth, kAutoFast };
enum Character { kTransparent = 0, kPunchy, kWarm };
enum DitherBits { kDitherOff = 0, kDither24, kDither20, kDither16 };
enum DitherShape { kTpdfFlat = 0, kShaped1, kShaped2 };
} // namespace ofx::limiter
