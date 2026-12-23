// Parameter ids of Officina Console Saturation. Stable: never change them after a release.
#pragma once

namespace ofx::consolesaturation::ids
{
inline constexpr const char* model = "model";
inline constexpr const char* drive = "drive";
inline constexpr const char* inputTrim = "inputTrim";
inline constexpr const char* outputTrim = "outputTrim";
inline constexpr const char* noise = "noise";
inline constexpr const char* crosstalk = "crosstalk";
inline constexpr const char* variation = "variation";
inline constexpr const char* style = "style";
inline constexpr const char* highPass = "highPass";
inline constexpr const char* toneLow = "toneLow";
inline constexpr const char* toneHigh = "toneHigh";
inline constexpr const char* bassLift = "bassLift";
inline constexpr const char* spread = "spread";
inline constexpr const char* mix = "mix";
} // namespace ofx::consolesaturation::ids

namespace ofx::consolesaturation
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterDrive ///< peak of the normalised drive signal in dB relative to the stage ceiling (0 dB = ceiling reached)
};

enum Model { kClean, kWarm, kBright, kTubeAmp };
enum Style { kSubtle, kStrong };

/** Crosstalk values at or below this are "off". */
inline constexpr float kCrosstalkOff = -40.0f;
/** High-pass values below this are "off". */
inline constexpr float kHighPassMin = 20.0f;
} // namespace ofx::consolesaturation
