#include "OctaverProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::octaver::OctaverProcessor();
}
