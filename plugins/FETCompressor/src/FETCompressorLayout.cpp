#include "FETCompressorProcessor.h"

namespace ofx::fetcompressor
{
using namespace core;

juce::AudioProcessorValueTreeState::ParameterLayout FETCompressorProcessor::createLayout()
{
    namespace i = ids;
    const auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };
    const auto dbText = [] (float v, int) { return v <= -59.9f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    const auto dbParse = [] (const juce::String& t) { return t.containsIgnoreCase ("inf") ? -60.0f : t.getFloatValue(); };
    APVTS::ParameterLayout layout;
    layout.add (makeFloat (i::input, "Input", linearRange (-60.0f, 40.0f, 0.1f), 10.0f, "dB", 1, dbText, dbParse));
    layout.add (makeFloat (i::output, "Output", linearRange (-60.0f, 20.0f, 0.1f), 0.0f, "dB", 1, dbText, dbParse));
    layout.add (makeFloat (i::attack, "Attack", linearRange (1.0f, 7.0f, 0.01f), 3.0f, {}, 2));
    layout.add (makeFloat (i::release, "Release", linearRange (1.0f, 7.0f, 0.01f), 5.0f, {}, 2));
    layout.add (makeChoice (i::ratio, "Ratio", { "4", "8", "12", "20", "All" }, kR4));
    layout.add (makeBool (i::compOff, "Colour Only", false));
    layout.add (makeChoice (i::revision, "Colour", { "Clean", "Dirty" }, kClean));
    layout.add (makeFloat (i::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 25.0f, {}, 0, pct));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, pct));
    layout.add (makeChoice (i::meter, "Meter", { "GR", "Out" }, kMeterGrMode));
    return layout;
}
} // namespace ofx::fetcompressor
