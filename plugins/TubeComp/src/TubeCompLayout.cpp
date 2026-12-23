#include "TubeCompProcessor.h"

namespace ofx::tubecomp
{
using namespace core;

juce::AudioProcessorValueTreeState::ParameterLayout TubeCompProcessor::createLayout()
{
    namespace i = ids;
    const auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };
    const auto tcText = [] (float v, int) { return juce::String (juce::roundToInt (v)); };
    APVTS::ParameterLayout layout;
    for (int c = 0; c < 2; ++c)
    {
        const juce::String suffix = c == 0 ? " L" : " R";
        layout.add (makeFloat (c == 0 ? i::inputL : i::inputR, ("Input" + suffix).toRawUTF8(),
                               linearRange (-20.0f, 20.0f, 0.1f), 0.0f, "dB", 1));
        layout.add (makeFloat (c == 0 ? i::thresholdL : i::thresholdR, ("Threshold" + suffix).toRawUTF8(),
                               linearRange (0.0f, 10.0f, 0.1f), 3.0f, {}, 1));
        layout.add (makeFloat (c == 0 ? i::timeConstantL : i::timeConstantR, ("Time Constant" + suffix).toRawUTF8(),
                               linearRange (1.0f, 6.0f, 1.0f), 2.0f, {}, 0, tcText));
        layout.add (makeFloat (c == 0 ? i::outputL : i::outputR, ("Output" + suffix).toRawUTF8(),
                               linearRange (-20.0f, 20.0f, 0.1f), 0.0f, "dB", 1));
    }
    layout.add (makeChoice (i::link, "Link", { "Left/Right", "Linked", "Mid/Side" }, kLinked));
    layout.add (makeChoice (i::character, "Character", { "Clean", "Glue" }, kClean));
    layout.add (makeFloat (i::drive, "Drive", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, pct));
    return layout;
}
} // namespace ofx::tubecomp
