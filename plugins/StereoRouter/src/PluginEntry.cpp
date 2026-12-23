#include "StereoRouterProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::stereoRouter::StereoRouterProcessor();
}
