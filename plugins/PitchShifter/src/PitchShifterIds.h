// Parameter ids. Stable: never rename after release (stored in sessions).
#pragma once

#include <array>
#include <string>

namespace ofx::pitchshifter::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* quality = "quality";
inline constexpr const char* formant = "formant";
inline constexpr const char* formantShift = "formantShift";
inline constexpr const char* semitones = "semitones";
inline constexpr const char* cents = "cents";
inline constexpr const char* mix = "mix";
inline constexpr const char* direct = "direct";
inline constexpr const char* directLevel = "directLevel";
inline constexpr const char* directPan = "directPan";
inline constexpr const char* directDelay = "directDelay";
inline constexpr const char* animation = "animation";
inline constexpr const char* link = "link";
inline constexpr const char* outGain = "outGain";
inline constexpr const char* followScale = "followScale";
inline constexpr const char* scaleKey = "scaleKey";
inline constexpr const char* scaleType = "scaleType";

inline constexpr int kVoices = 6;
enum VoiceField { vOn = 0, vLevel, vPan, vDelay, vPitch, vCents, vFormant, kVoiceFields };

/** Per-voice id: on1, level1, pan1, delay1, pitch1, cents1, formant1 ... (k = 1..6). Stable storage. */
inline const char* voice (VoiceField f, int k)
{
    static const std::array<std::array<std::string, kVoiceFields>, kVoices> table = [] {
        static const char* names[kVoiceFields] = { "on", "level", "pan", "delay", "pitch", "cents", "formant" };
        std::array<std::array<std::string, kVoiceFields>, kVoices> t;
        for (int v = 0; v < kVoices; ++v)
            for (int field = 0; field < kVoiceFields; ++field)
                t[(size_t) v][(size_t) field] = std::string (names[field]) + std::to_string (v + 1);
        return t;
    }();
    return table[(size_t) (k - 1)][(size_t) f].c_str();
}
} // namespace ofx::pitchshifter::ids

namespace ofx::pitchshifter
{
enum MeterSlot { kMeterOutL = 0, kMeterOutR };
enum Mode { kShift = 0, kHarmony };
enum Quality { kLowLatency = 0, kHighQuality };
} // namespace ofx::pitchshifter
