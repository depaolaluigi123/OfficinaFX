#include "ImpulseResponseLoaderProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::impulseresponseloader::ImpulseResponseLoaderProcessor();
}
