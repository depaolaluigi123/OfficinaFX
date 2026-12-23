#include "PseudoStereoProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::pseudostereo::PseudoStereoProcessor();
}
