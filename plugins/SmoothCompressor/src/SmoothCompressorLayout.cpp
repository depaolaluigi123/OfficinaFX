#include "SmoothCompressorProcessor.h"

namespace ofx::smoothcompressor
{
using namespace core;

juce::AudioProcessorValueTreeState::ParameterLayout SmoothCompressorProcessor::createLayout()
{
    namespace i = ids;
    const auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    const auto ratioText = [] (float v, int) { return v >= 49.5f ? juce::String ("inf") : juce::String (v, 1) + ":1"; };
    const auto ratioParse = [] (const juce::String& t) { return t.containsIgnoreCase ("inf") ? 50.0f : t.getFloatValue(); };
    APVTS::ParameterLayout layout;
    layout.add (makeFloat (i::threshold, "Threshold", linearRange (-60.0f, 0.0f, 0.1f), -18.0f, "dB", 1));
    layout.add (makeFloat (i::ratio, "Ratio", logRange (1.0f, 50.0f), 3.0f, {}, 1, ratioText, ratioParse));
    layout.add (makeFloat (i::attack, "Attack", logRange (0.01f, 500.0f), 10.0f, {}, 2, ms, parseMilliseconds));
    layout.add (makeFloat (i::release, "Release", logRange (1.0f, 5000.0f), 150.0f, {}, 0, ms, parseMilliseconds));
    layout.add (makeBool (i::autoRelease, "Auto Release", false));
    layout.add (makeChoice (i::releaseSync, "Release Sync", { "Off", "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar" }, 0));
    layout.add (makeFloat (i::punch, "Punch", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeChoice (i::character, "Character", { "Electro", "Opto" }, kElectro));
    layout.add (makeChoice (i::tone, "Tone", { "Warm", "Smooth" }, kSmooth));
    layout.add (makeBool (i::limiter, "Limiter", false));
    layout.add (makeFloat (i::makeup, "Makeup", linearRange (-12.0f, 30.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeBool (i::autoMakeup, "Auto Makeup", false));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, pct));
    layout.add (makeFloat (i::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeBool (i::simple, "Simple View", false));
    return layout;
}
} // namespace ofx::smoothcompressor
