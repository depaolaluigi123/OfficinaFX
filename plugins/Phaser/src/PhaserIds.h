// Officina Phaser - parameter ids. These are stored in sessions: never rename them after a release.
#pragma once

namespace ofx::phaser
{
namespace ids
{
    inline constexpr const char* notches = "notches";
    inline constexpr const char* minFreq = "minFreq";
    inline constexpr const char* maxFreq = "maxFreq";
    inline constexpr const char* rate = "rate";
    inline constexpr const char* sync = "sync";
    inline constexpr const char* waveform = "waveform";
    inline constexpr const char* depth = "depth";
    inline constexpr const char* feedback = "feedback";
    inline constexpr const char* invFeedback = "invFeedback";
    inline constexpr const char* fbDelay = "fbDelay";
    inline constexpr const char* fbDecay = "fbDecay";
    inline constexpr const char* fbDensity = "fbDensity";
    inline constexpr const char* fbLowCut = "fbLowCut";
    inline constexpr const char* fbHighCut = "fbHighCut";
    inline constexpr const char* stereo = "stereo";
    inline constexpr const char* preDelay = "preDelay";
    inline constexpr const char* wetMode = "wetMode";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* pause = "pause";
    inline constexpr const char* mono = "mono";
    inline constexpr const char* structure = "structure";
    inline constexpr const char* stages = "stages";
} // namespace ids

enum Waveform { kSine = 0, kTriangle, kSawUp, kSawDown, kSquare, kRandom };
enum Structure { kByStages = 0, kByNotches };
enum WetMode { kMixMode = 0, kWetOnly };

enum MeterSlot { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };
} // namespace ofx::phaser
