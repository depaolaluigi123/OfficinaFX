#include "PreampProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::preamp::PreampProcessor();
}
