// OfficinaFX - helpers to declare parameters. GPLv3.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace ofx::core
{
using TextFn = std::function<juce::String (float value, int maxLength)>;
using ParseFn = std::function<float (const juce::String& text)>;

/** Parameter ids shared by every plugin of the suite. */
namespace suite_ids
{
    inline constexpr const char* mono = "mono";
    inline constexpr const char* bypass = "bypass";
} // namespace suite_ids

juce::NormalisableRange<float> linearRange (float lo, float hi, float step = 0.0f);

/** Logarithmic (exponential) mapping; lo must be > 0. */
juce::NormalisableRange<float> logRange (float lo, float hi);

std::unique_ptr<juce::AudioParameterFloat> makeFloat (const char* id, const char* name,
                                                      juce::NormalisableRange<float> range, float defaultValue,
                                                      const juce::String& unit = {}, int decimals = 1,
                                                      TextFn text = {}, ParseFn parse = {});

std::unique_ptr<juce::AudioParameterBool> makeBool (const char* id, const char* name, bool defaultValue);

std::unique_ptr<juce::AudioParameterChoice> makeChoice (const char* id, const char* name,
                                                        const juce::StringArray& choices, int defaultIndex);

/** Ready-made text formatters. */
juce::String formatMilliseconds (float ms);
juce::String formatFrequency (float hz);
float parseMilliseconds (const juce::String& text);
float parseFrequency (const juce::String& text);
} // namespace ofx::core
