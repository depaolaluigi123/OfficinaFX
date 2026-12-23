#include "ConsoleEQProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::consoleeq::ConsoleEQProcessor();
}
