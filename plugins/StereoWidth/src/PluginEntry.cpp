#include "StereoWidthProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::stereowidth::StereoWidthProcessor();
}
