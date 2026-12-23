// Parameter ids of Officina EnvelopeFX. Stable: they are stored in sessions.
#pragma once

namespace ofx::envelopefx::ids
{
inline constexpr const char* envLength = "envLength";
inline constexpr const char* sync = "sync";
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* volumeRange = "volumeRange";
inline constexpr const char* lowCutRange = "lowCutRange";
inline constexpr const char* lowCutRes = "lowCutRes";
inline constexpr const char* highCutRange = "highCutRange";
inline constexpr const char* highCutRes = "highCutRes";
inline constexpr const char* glitchRange = "glitchRange";
inline constexpr const char* delayRange = "delayRange";
inline constexpr const char* delayTimeFactor = "delayTimeFactor";
inline constexpr const char* delayFeedback = "delayFeedback";
inline constexpr const char* delayLowCut = "delayLowCut";
inline constexpr const char* delayLowRes = "delayLowRes";
inline constexpr const char* delayHighCut = "delayHighCut";
inline constexpr const char* delayHighRes = "delayHighRes";
inline constexpr const char* mix = "mix";
} // namespace ofx::envelopefx::ids

namespace ofx::envelopefx
{
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR
};
} // namespace ofx::envelopefx
