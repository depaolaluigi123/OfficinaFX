#include "VocoderProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::vocoder::VocoderProcessor();
}
