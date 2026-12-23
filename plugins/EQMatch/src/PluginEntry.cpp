#include "EQMatchProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::eqmatch::EQMatchProcessor();
}
