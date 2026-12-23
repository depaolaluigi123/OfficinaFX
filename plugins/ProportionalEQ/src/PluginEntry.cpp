#include "ProportionalEQProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::proportionaleq::ProportionalEQProcessor();
}
