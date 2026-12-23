#include "HeadphonesSpeakerSimProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::headphonesspeakersim::HeadphonesSpeakerSimProcessor();
}
