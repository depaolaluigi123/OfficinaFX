#include "MovingSoundSourceProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::movingsoundsource::MovingSoundSourceProcessor();
}
