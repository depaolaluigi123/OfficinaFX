#include "UpwardDownwardCompressorProcessor.h"

// Entry point used by the plugin wrappers (VST3, Standalone, ...).
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::upwarddownwardcompressor::UpwardDownwardCompressorProcessor();
}