#include "ResonanceSuppressorProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::resonancesuppressor::ResonanceSuppressorProcessor();
}
