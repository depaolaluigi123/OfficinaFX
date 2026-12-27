#include "AudioToMidiProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::a2m::AudioToMidiProcessor();
}
