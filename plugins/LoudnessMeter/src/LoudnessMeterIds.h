// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::loudnessmeter::ids
{
inline constexpr const char* preset = "preset";
inline constexpr const char* target = "target";
inline constexpr const char* truePeakMax = "truePeakMax";
inline constexpr const char* shortMax = "shortMax";
inline constexpr const char* shortMin = "shortMin";
inline constexpr const char* momentaryScale = "momentaryScale";
inline constexpr const char* channels = "channels";
inline constexpr const char* followTransport = "followTransport";
inline constexpr const char* integration = "integration";
inline constexpr const char* inputGain = "inputGain";
inline constexpr const char* truePeakLimiter = "truePeakLimiter";
inline constexpr const char* hpOn = "hpOn";
inline constexpr const char* hpFreq = "hpFreq";
inline constexpr const char* lpOn = "lpOn";
inline constexpr const char* lpFreq = "lpFreq";
inline constexpr const char* meterMode = "meterMode";
} // namespace ofx::loudnessmeter::ids

namespace ofx::loudnessmeter
{
enum Standard { kEbuR128 = 0, kAtsc, kStreaming, kPodcast, kCustom };
enum Integration { kPlay = 0, kPause, kResetState };
enum MeterMode { kMeterLR = 0, kMeterSumDiff };

struct StandardValues
{
    float target, truePeak;
};
inline constexpr StandardValues kStandards[4] = { { -23.0f, -1.0f }, { -24.0f, -2.0f }, { -14.0f, -1.0f }, { -16.0f, -1.0f } };
} // namespace ofx::loudnessmeter
