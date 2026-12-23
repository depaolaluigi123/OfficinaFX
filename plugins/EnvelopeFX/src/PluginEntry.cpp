#include "EnvelopeFXProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::envelopefx::EnvelopeFXProcessor();
}
