#include "ClippingRepairProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::clippingrepair::ClippingRepairProcessor();
}
