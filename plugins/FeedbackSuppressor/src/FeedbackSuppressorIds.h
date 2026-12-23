// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::feedbacksuppressor::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* maxNotches = "maxNotches";
inline constexpr const char* sensitivity = "sensitivity";
inline constexpr const char* notchDepth = "notchDepth";
inline constexpr const char* notchWidth = "notchWidth";
inline constexpr const char* release = "release";
inline constexpr const char* reset = "reset";
inline constexpr const char* gainOut = "gainOut";
} // namespace ofx::feedbacksuppressor::ids

namespace ofx::feedbacksuppressor
{
inline constexpr int kMaxSlots = 24;
enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR
};
enum Mode
{
    kSetup = 0,
    kLive
};
} // namespace ofx::feedbacksuppressor
