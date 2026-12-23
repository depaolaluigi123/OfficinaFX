#include "AnalogizerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::analogizer::AnalogizerProcessor();
}
