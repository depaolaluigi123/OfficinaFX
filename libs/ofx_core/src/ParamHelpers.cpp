#include <ofx/core/ParamHelpers.h>

#include <cmath>

namespace ofx::core
{
juce::NormalisableRange<float> linearRange (float lo, float hi, float step)
{
    return { lo, hi, step };
}

juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float s, float e, float v) { return s * std::pow (e / s, juce::jlimit (0.0f, 1.0f, v)); },
             [] (float s, float e, float v) { return std::log (juce::jmax (v, s) / s) / std::log (e / s); },
             [lo, hi] (float, float, float v) { return juce::jlimit (lo, hi, v); } };
}

std::unique_ptr<juce::AudioParameterFloat> makeFloat (const char* id, const char* name,
                                                      juce::NormalisableRange<float> range, float defaultValue,
                                                      const juce::String& unit, int decimals,
                                                      TextFn text, ParseFn parse)
{
    if (! text)
        text = [decimals] (float v, int) { return juce::String (v, decimals); };
    if (! parse)
        parse = [] (const juce::String& t) { return t.getFloatValue(); };

    auto attributes = juce::AudioParameterFloatAttributes()
                          .withLabel (unit)
                          .withStringFromValueFunction (std::move (text))
                          .withValueFromStringFunction (std::move (parse));

    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range,
                                                        defaultValue, attributes);
}

std::unique_ptr<juce::AudioParameterBool> makeBool (const char* id, const char* name, bool defaultValue)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, defaultValue);
}

std::unique_ptr<juce::AudioParameterChoice> makeChoice (const char* id, const char* name,
                                                        const juce::StringArray& choices, int defaultIndex)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, choices, defaultIndex);
}

juce::String formatMilliseconds (float ms)
{
    if (ms >= 1000.0f)
        return juce::String (ms / 1000.0f, 2) + " s";
    if (ms >= 100.0f)
        return juce::String (juce::roundToInt (ms)) + " ms"; // 0 decimals would print them all
    if (ms >= 10.0f)
        return juce::String (ms, 1) + " ms";
    return juce::String (ms, 2) + " ms";
}

juce::String formatFrequency (float hz)
{
    if (hz >= 10000.0f)
        return juce::String (hz / 1000.0f, 1) + " kHz";
    if (hz >= 1000.0f)
        return juce::String (hz / 1000.0f, 2) + " kHz";
    return juce::String (hz, hz >= 100.0f ? 0 : 1) + " Hz";
}

float parseMilliseconds (const juce::String& text)
{
    const auto t = text.trim().toLowerCase();
    const float v = t.getFloatValue();
    if (t.endsWith ("ms"))
        return v;
    if (t.endsWith ("s"))
        return v * 1000.0f;
    return v;
}

float parseFrequency (const juce::String& text)
{
    const auto t = text.trim().toLowerCase();
    const float v = t.getFloatValue();
    return t.contains ("k") ? v * 1000.0f : v;
}
} // namespace ofx::core
