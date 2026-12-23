#include "PassiveEQProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::passiveeq::PassiveEQProcessor();
}
