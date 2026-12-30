// OfficinaFX - knob laws and parameter helpers of the guitar and bass plugins. GPLv3.
#include <ofx/rig/KnobLaws.h>

#include <ofx/core/ParamHelpers.h>

namespace ofx::rig
{
juce::String formatDb (float db)
{
    if (std::abs (db) < 0.05f)
        return "0.0 dB";
    return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
}

namespace
{
std::unique_ptr<juce::AudioParameterFloat> makeKnob (const char* id, const char* name, float defaultValue,
                                                     core::TextFn text, core::ParseFn parse)
{
    return core::makeFloat (id, name, core::linearRange (kKnobMin, kKnobMax, 0.1f), defaultValue, {}, 1,
                            std::move (text), std::move (parse));
}
} // namespace

std::unique_ptr<juce::AudioParameterFloat> makeUnitKnob (const char* id, const char* name, float defaultValue)
{
    return makeKnob (id, name, defaultValue,
                     [] (float v, int) { return juce::String (v, 1); },
                     [] (const juce::String& t) { return t.getFloatValue(); });
}

std::unique_ptr<juce::AudioParameterFloat> makeThresholdKnob (const char* id, const char* name, float dbAt0, float dbAt10)
{
    const float perStep = (dbAt10 - dbAt0) / kKnobMax;
    return makeKnob (id, name, kKnobDefault,
                     [dbAt0, perStep] (float v, int) { return formatDb (dbAt0 + v * perStep); },
                     [dbAt0, perStep] (const juce::String& t) { return (t.getFloatValue() - dbAt0) / perStep; });
}

std::unique_ptr<juce::AudioParameterFloat> makeDbKnob (const char* id, const char* name)
{
    return makeThresholdKnob (id, name, bipolarDb (kKnobMin), bipolarDb (kKnobMax));
}
} // namespace ofx::rig
