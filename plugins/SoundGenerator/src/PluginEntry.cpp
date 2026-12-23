#include "SoundGeneratorProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::soundgenerator::SoundGeneratorProcessor();
}
