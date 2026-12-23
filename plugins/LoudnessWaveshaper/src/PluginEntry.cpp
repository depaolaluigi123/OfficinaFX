#include "LoudnessWaveshaperProcessor.h"

// Entry point used by the plugin wrappers (VST3, Standalone, ...).
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::loudnesswaveshaper::LoudnessWaveshaperProcessor();
}