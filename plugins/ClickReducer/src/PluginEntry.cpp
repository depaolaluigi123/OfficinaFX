#include "ClickReducerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::clickreducer::ClickReducerProcessor();
}
