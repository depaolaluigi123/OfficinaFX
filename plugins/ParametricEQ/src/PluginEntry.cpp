#include "ParametricEQProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::parametriceq::ParametricEQProcessor();
}
