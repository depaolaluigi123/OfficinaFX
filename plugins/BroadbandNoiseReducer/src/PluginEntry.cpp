#include "BroadbandNoiseReducerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::broadbandnoisereducer::BroadbandNoiseReducerProcessor();
}
