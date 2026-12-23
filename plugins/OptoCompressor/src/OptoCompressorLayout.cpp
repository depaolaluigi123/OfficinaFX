#include "OptoCompressorProcessor.h"

namespace ofx::optocompressor
{
using namespace core;

juce::AudioProcessorValueTreeState::ParameterLayout OptoCompressorProcessor::createLayout()
{
    namespace i = ids;
    const auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };
    APVTS::ParameterLayout layout;
    layout.add (makeFloat (i::peakReduction, "Peak Reduction", linearRange (0.0f, 100.0f, 0.1f), 40.0f, {}, 1));
    layout.add (makeFloat (i::gain, "Gain", linearRange (0.0f, 40.0f, 0.1f), 6.0f, "dB", 1));
    layout.add (makeChoice (i::mode, "Mode", { "Compress", "Limit" }, kCompress));
    layout.add (makeChoice (i::cell, "Cell", { "A", "B" }, kCellA));
    layout.add (makeFloat (i::hfEmphasis, "HF Emphasis", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::analog, "Analog", linearRange (0.0f, 100.0f, 1.0f), 0.0f, {}, 0, pct));
    layout.add (makeFloat (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, {}, 0, pct));
    layout.add (makeFloat (i::outGain, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    layout.add (makeChoice (i::vuMode, "VU Mode", { "GR", "In", "Out" }, kVuGr));
    return layout;
}
} // namespace ofx::optocompressor
