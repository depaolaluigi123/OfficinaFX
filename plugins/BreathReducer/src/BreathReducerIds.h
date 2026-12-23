// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::breathreducer::ids
{
inline constexpr const char* energyThreshold = "energyThreshold";
inline constexpr const char* breathThreshold = "breathThreshold";
inline constexpr const char* reduction = "reduction";
inline constexpr const char* fadeIn = "fadeIn";
inline constexpr const char* fadeOut = "fadeOut";
inline constexpr const char* roomTone = "roomTone";
inline constexpr const char* monitor = "monitor";
} // namespace ofx::breathreducer::ids

namespace ofx::breathreducer
{
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR
};
enum Monitor
{
    kOutput = 0,
    kBreaths,
    kVoice
};
} // namespace ofx::breathreducer
