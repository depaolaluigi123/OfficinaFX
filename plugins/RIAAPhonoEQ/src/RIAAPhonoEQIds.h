// Parameter ids of Officina RIAA Phono EQ. Stable: never change them after a release.
#pragma once

namespace ofx::riaaphonoeq::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* curve = "curve";
inline constexpr const char* gain = "gain";
} // namespace ofx::riaaphonoeq::ids

namespace ofx::riaaphonoeq
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};

enum Mode
{
    kPlayback = 0,
    kRecord,
    kOff
};

enum Curve
{
    kRiaa = 0,
    kRiaaIec
};
} // namespace ofx::riaaphonoeq
