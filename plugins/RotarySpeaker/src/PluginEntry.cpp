#include "RotarySpeakerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::rotary::RotaryProcessor();
}
