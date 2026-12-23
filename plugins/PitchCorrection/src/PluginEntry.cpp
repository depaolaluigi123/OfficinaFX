#include "PitchCorrectionProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::pitchcorrection::PitchCorrectionProcessor();
}
