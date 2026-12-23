// Parameter ids. Stable: they are stored in sessions.
#pragma once

namespace ofx::soundgenerator::ids
{
inline constexpr const char* on = "on";
inline constexpr const char* signal = "signal";
inline constexpr const char* frequency = "frequency";
inline constexpr const char* frequency2 = "frequency2";
inline constexpr const char* level = "level";
inline constexpr const char* channels = "channels";
inline constexpr const char* sweepStart = "sweepStart";
inline constexpr const char* sweepEnd = "sweepEnd";
inline constexpr const char* sweepTime = "sweepTime";
inline constexpr const char* sweepLoop = "sweepLoop";
inline constexpr const char* impulseRate = "impulseRate";
inline constexpr const char* addInput = "addInput";
} // namespace ofx::soundgenerator::ids

namespace ofx::soundgenerator
{
/** Indices of the `signal` choice. */
enum SignalType
{
    kSine = 0,
    kSquare,
    kTriangle,
    kSaw,
    kWhiteNoise,
    kPinkNoise,
    kBrownNoise,
    kSweep,
    kImpulses,
    kTwoTones,
    kNumSignals
};

/** Indices of the `channels` choice. */
enum Channels
{
    kBoth = 0,
    kLeft,
    kRight,
    kOpposite,
    kNumChannelModes
};

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};
} // namespace ofx::soundgenerator
