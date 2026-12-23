#include "ReverbReducerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::reverbreducer::ReverbReducerProcessor();
}
