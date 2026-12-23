// Parameter ids. Stable: they are stored in sessions.
#pragma once

#include <string>
#include <vector>

namespace ofx::stringresonator
{
inline constexpr int kVoices = 6;
}

namespace ofx::stringresonator::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* chord = "chord";
inline constexpr const char* root = "root";
inline constexpr const char* midi = "midi";
inline constexpr const char* decay = "decay";
inline constexpr const char* brightness = "brightness";
inline constexpr const char* detune = "detune";
inline constexpr const char* polarity = "polarity";
inline constexpr const char* lowCut = "lowCut";
inline constexpr const char* mix = "mix";
inline constexpr const char* outGain = "outGain";

enum VoiceField { fNote = 0, fLevel, fPan, kVoiceFields };

/** Per-voice ids: note1..note6, level1..level6, pan1..pan6 (k = 1..6). The strings live in a static table. */
inline const char* voice (VoiceField f, int k)
{
    static const std::vector<std::string> table = []
    {
        static const char* names[kVoiceFields] = { "note", "level", "pan" };
        std::vector<std::string> t;
        for (int field = 0; field < kVoiceFields; ++field)
            for (int v = 0; v < kVoices; ++v)
                t.push_back (std::string (names[field]) + std::to_string (v + 1));
        return t;
    }();
    return table[(size_t) f * (size_t) kVoices + (size_t) (k - 1)].c_str();
}
inline const char* note (int k) { return voice (fNote, k); }
inline const char* level (int k) { return voice (fLevel, k); }
inline const char* pan (int k) { return voice (fPan, k); }
} // namespace ofx::stringresonator::ids

namespace ofx::stringresonator
{
enum Mode { kStrings = 0, kComb };
enum Chord { kCustom = 0, kUnison, kOctaves, kFifths, kMajor, kMinor, kSus4, kMajor7, kMinor7, kDominant7, kNumChords };
enum Polarity { kPositive = 0, kNegative };

enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterVoice0 ///< six slots from here
};
} // namespace ofx::stringresonator
