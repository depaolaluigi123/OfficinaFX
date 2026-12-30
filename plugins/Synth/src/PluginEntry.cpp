#include "SynthProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::synth::SynthProcessor();
}
