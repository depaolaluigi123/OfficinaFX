#include "RigChainProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::rigchain::RigChainProcessor();
}
