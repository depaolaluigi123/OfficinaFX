#include "TunerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::tuner::TunerProcessor();
}
