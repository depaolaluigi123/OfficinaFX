#include "ShimmerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::shimmer::ShimmerProcessor();
}
