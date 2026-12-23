// Officina Flanger - parameter ids. These are stored in sessions: never rename them after a release.
#pragma once

namespace ofx::flanger
{
namespace ids
{
    inline constexpr const char* delay = "delay";
    inline constexpr const char* depth = "depth";
    inline constexpr const char* rate = "rate";
    inline constexpr const char* sync = "sync";
    inline constexpr const char* waveform = "waveform";
    inline constexpr const char* feedback = "feedback";
    inline constexpr const char* invertMix = "invertMix";
    inline constexpr const char* stereo = "stereo";
    inline constexpr const char* independentLR = "independentLR";
    inline constexpr const char* rateR = "rateR";
    inline constexpr const char* depthR = "depthR";
    inline constexpr const char* feedbackR = "feedbackR";
    inline constexpr const char* filterOn = "filterOn";
    inline constexpr const char* filterType = "filterType";
    inline constexpr const char* filterFreq = "filterFreq";
    inline constexpr const char* tapeMode = "tapeMode";
    inline constexpr const char* stop = "stop";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* mono = "mono";
} // namespace ids

enum Waveform { kSine = 0, kTriangle, kExp, kRandom };
enum FilterType { kLowPass = 0, kHighPass };

enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::flanger