#include "HumReducerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::humreducer::HumReducerProcessor();
}
