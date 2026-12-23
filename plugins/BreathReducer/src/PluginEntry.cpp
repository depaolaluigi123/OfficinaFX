#include "BreathReducerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::breathreducer::BreathReducerProcessor();
}
