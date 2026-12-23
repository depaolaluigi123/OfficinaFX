#include "AmpProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::amp::AmpProcessor();
}
