#include "PhaserProcessor.h"

// Entry point used by the plugin wrappers.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::phaser::PhaserProcessor();
}
