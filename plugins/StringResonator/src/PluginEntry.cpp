#include "StringResonatorProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::stringresonator::StringResonatorProcessor();
}
