#include "DiodeCompressorProcessor.h"

namespace ofx::diodecompressor
{
using namespace core;

juce::AudioProcessorValueTreeState::ParameterLayout DiodeCompressorProcessor::createLayout()
{
    namespace i = ids;
    const auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };
    const auto ratioText = [] (float v, int) { return v >= 19.95f ? juce::String ("inf") : juce::String (v, 1) + ":1"; };
    const auto ratioParse = [] (const juce::String& t) { return t.containsIgnoreCase ("inf") ? 20.0f : t.getFloatValue(); };
    const auto ms = [] (float v, int) { return formatMilliseconds (v); };
    APVTS::ParameterLayout layout;
    layout.add (makeFloat (i::input, "Input", linearRange (-20.0f, 20.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (i::compress, "Compression", linearRange (0.0f, 100.0f, 0.1f), 30.0f, {}, 1));
    layout.add (makeFloat (i::ratio, "Ratio", linearRange (1.5f, 20.0f, 0.1f), 4.0f, {}, 1, ratioText, ratioParse));
    layout.add (makeFloat (i::attack, "Attack", logRange (0.1f, 20.0f), 5.0f, {}, 1, ms, parseMilliseconds));
    layout.add (makeFloat (i::releaseComp, "Release Comp", logRange (50.0f, 2000.0f), 300.0f, {}, 0, ms, parseMilliseconds));
    layout.add (makeBool (i::limit, "Limiter", false));
    layout.add (makeFloat (i::limitLevel, "Limiter Level", linearRange (-20.0f, 0.0f, 0.1f), -3.0f, "dB", 1));
    layout.add (makeFloat (i::releaseLimit, "Release Limit", logRange (20.0f, 800.0f), 120.0f, {}, 0, ms, parseMilliseconds));
    layout.add (makeChoice (i::deEss, "De-Ess", { "Off", "4k", "6k", "8k", "10k" }, kDeEssOff));
    layout.add (makeFloat (i::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::output, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, pct));
    return layout;
}
} // namespace ofx::diodecompressor
