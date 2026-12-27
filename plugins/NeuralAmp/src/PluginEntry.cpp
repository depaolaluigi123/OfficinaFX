#include "NeuralAmpProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::neuralAmp::NeuralAmpProcessor();
}
