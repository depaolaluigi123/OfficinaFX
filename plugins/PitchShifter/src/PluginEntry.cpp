#include "PitchShifterProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::pitchshifter::PitchShifterProcessor();
}
