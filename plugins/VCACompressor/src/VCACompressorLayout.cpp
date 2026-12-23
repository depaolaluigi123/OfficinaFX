#include "VCACompressorProcessor.h"

namespace ofx::vcacompressor
{
using namespace core;

namespace
{
    juce::String ratioText (float v, int)
    {
        return v >= 19.95f ? juce::String ("inf") : juce::String (v, 1) + ":1";
    }
    float parseRatio (const juce::String& t)
    {
        return t.containsIgnoreCase ("inf") ? 20.0f : t.getFloatValue();
    }
    juce::String pct (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
}

juce::AudioProcessorValueTreeState::ParameterLayout VCACompressorProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout layout;
    layout.add (makeChoice (i::model, "Model", { "Stepped", "Peak", "RMS" }, kModelRms));
    layout.add (makeFloat (i::threshold, "Threshold", linearRange (-40.0f, 20.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeFloat (i::ratio, "Ratio", linearRange (1.0f, 20.0f, 0.1f), 4.0f, {}, 1, ratioText, parseRatio));
    layout.add (makeFloat (i::attack, "Attack", logRange (0.1f, 100.0f), 10.0f, {}, 1,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeFloat (i::release, "Release", logRange (10.0f, 3000.0f), 150.0f, {}, 0,
                           [] (float v, int) { return formatMilliseconds (v); }, parseMilliseconds));
    layout.add (makeBool (i::autoRelease, "Auto Release", false));
    layout.add (makeChoice (i::knee, "Knee", { "Hard", "Medium", "Soft" }, kHard));
    layout.add (makeChoice (i::detectorTopology, "Detector Topology", { "Feed-forward", "Feedback" }, kFeedForward));
    layout.add (makeChoice (i::scHpf, "Sidechain HPF", { "Off", "60 Hz", "90 Hz", "150 Hz" }, 0));
    layout.add (makeBool (i::scTilt, "Sidechain tilt", false));
    layout.add (makeChoice (i::linkMode, "Link Mode", { "Stereo", "Dual", "M/S" }, kStereo));
    layout.add (makeFloat (i::makeup, "Makeup", linearRange (-10.0f, 30.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeBool (i::autoMakeup, "Auto Makeup", false));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, pct));
    layout.add (makeFloat (i::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return layout;
}
} // namespace ofx::vcacompressor
