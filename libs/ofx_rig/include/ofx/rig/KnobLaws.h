// OfficinaFX - knob laws and parameter helpers of the guitar and bass plugins. All knobs are 0..10. GPLv3.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <memory>

namespace ofx::rig
{
inline constexpr float kKnobMin = 0.0f;
inline constexpr float kKnobMax = 10.0f;
inline constexpr float kKnobDefault = 5.0f;

/** Gain, Level, Bass, Mid and Treble: -20..+20 dB, exactly 0 dB at 5. */
inline float bipolarDb (float knob) noexcept { return (knob - 5.0f) * 4.0f; }
inline float bipolarGain (float knob) noexcept { return std::pow (10.0f, bipolarDb (knob) * 0.05f); }

/** Safety ceiling of the plugin output. Up to +24 dBFS it changes nothing (bit-exact); louder peaks, which only
    several boosts together can reach, bend smoothly and never pass +30 dBFS. Expects finite samples. */
inline float outputCeiling (float x) noexcept
{
    constexpr float knee = 15.848932f, range = 31.622777f - knee;
    const float a = std::abs (x);
    return a <= knee ? x : std::copysign (knee + range * std::tanh ((a - knee) / range), x);
}

/** Noise gate threshold: -80..-20 dB. */
inline float gateThresholdDb (float knob) noexcept { return -80.0f + knob * 6.0f; }
/** Compressor threshold: -40..0 dB. */
inline float compThresholdDb (float knob) noexcept { return -40.0f + knob * 4.0f; }

/** "+4.0 dB", "0.0 dB", "-20.0 dB". */
juce::String formatDb (float db);

/** 0..10 knob shown as "0.0".."10.0" (Gain, Reverb). */
std::unique_ptr<juce::AudioParameterFloat> makeUnitKnob (const char* id, const char* name,
                                                         float defaultValue = kKnobDefault);

/** 0..10 knob, default 5, shown with bipolarDb() as text (Level, Bass, Mid, Treble). */
std::unique_ptr<juce::AudioParameterFloat> makeDbKnob (const char* id, const char* name);

/** 0..10 knob, default 5, shown as the dB value of a linear law from dbAt0 to dbAt10 (thresholds). */
std::unique_ptr<juce::AudioParameterFloat> makeThresholdKnob (const char* id, const char* name,
                                                              float dbAt0, float dbAt10);
} // namespace ofx::rig
