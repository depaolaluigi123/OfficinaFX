#include "InductorEQProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::inductoreq::InductorEQProcessor();
}
