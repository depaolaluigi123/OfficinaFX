#include "ReverbProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::reverb::ReverbProcessor();
}
