#include "PlosiveReducerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::plosivereducer::PlosiveReducerProcessor();
}
