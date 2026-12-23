// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::preamp::ids
{
inline constexpr const char* input = "input";
inline constexpr const char* output = "output";
inline constexpr const char* color = "color";
inline constexpr const char* style = "style";
inline constexpr const char* highPass = "highPass";
inline constexpr const char* matchLevel = "matchLevel";
inline constexpr const char* drift = "drift";
inline constexpr const char* quality = "quality";
} // namespace ofx::preamp::ids

namespace ofx::preamp
{
/** Property of the value tree state that holds the per-instance drift seed (32 bit, stored as a number). */
inline constexpr const char* kDriftSeedProperty = "driftSeed";

/** Indices of the `style` choice. */
enum Style
{
    kLowWarm = 0,
    kTape,
    kMidForward,
    kClipper,
    kBrightFirm,
    kNumStyles
};

/** Indices of the `quality` choice (oversampling 1x / 2x / 4x). */
enum Quality
{
    kQuality1x = 0,
    kQuality2x,
    kQuality4x,
    kNumQualities
};

/** Values of `highPass` below this many Hz mean Off (shown as "Off", no filter at all). */
inline constexpr float kHighPassOffBelow = 20.0f;

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::preamp
