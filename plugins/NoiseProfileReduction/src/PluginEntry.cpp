#include "NoiseProfileReductionProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::noiseprofilereduction::NoiseProfileReductionProcessor();
}
