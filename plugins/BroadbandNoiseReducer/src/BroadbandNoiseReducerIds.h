// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::broadbandnoisereducer::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* amount = "amount";
inline constexpr const char* threshold = "threshold";
inline constexpr const char* reduction = "reduction";
inline constexpr const char* attack = "attack";
inline constexpr const char* release = "release";
inline constexpr const char* smoothing = "smoothing";
inline constexpr const char* transients = "transients";
inline constexpr const char* learn = "learn";
inline constexpr const char* adaptive = "adaptive";
inline constexpr const char* resolution = "resolution";
inline constexpr const char* hfShelfFreq = "hfShelfFreq";
inline constexpr const char* hfShelfGain = "hfShelfGain";
inline constexpr const char* bandFreq[5] = { "bandFreq1", "bandFreq2", "bandFreq3", "bandFreq4", "bandFreq5" };
inline constexpr const char* bandThreshold[5] = { "bandThreshold1", "bandThreshold2", "bandThreshold3",
                                                  "bandThreshold4", "bandThreshold5" };
inline constexpr const char* bandReduction[5] = { "bandReduction1", "bandReduction2", "bandReduction3",
                                                  "bandReduction4", "bandReduction5" };
inline constexpr const char* bandQ = "bandQ";
inline constexpr const char* deHiss = "deHiss";
inline constexpr const char* hissReduction = "hissReduction";
inline constexpr const char* hissCutoff = "hissCutoff";
inline constexpr const char* warmth = "warmth";
inline constexpr const char* midSide = "midSide";
inline constexpr const char* listen = "listen";
inline constexpr const char* dband[6] = { "dband1", "dband2", "dband3", "dband4", "dband5", "dband6" };
inline constexpr const char* suggest = "suggest";
} // namespace ofx::broadbandnoisereducer::ids

namespace ofx::broadbandnoisereducer
{
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR,
    kMeterReduction
};
enum Mode
{
    kSimple = 0,
    kManual,
    kAdaptive,
    kDialogue
};
} // namespace ofx::broadbandnoisereducer
