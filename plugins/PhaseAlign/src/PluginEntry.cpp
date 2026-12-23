#include "PhaseAlignProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::phasealign::PhaseAlignProcessor();
}
