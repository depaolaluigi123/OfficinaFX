#include "GraphicEQProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::graphiceq::GraphicEQProcessor();
}
