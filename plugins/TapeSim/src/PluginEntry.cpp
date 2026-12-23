#include "TapeSimProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::tapesim::TapeSimProcessor();
}
