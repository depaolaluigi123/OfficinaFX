#include "DriveProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::drive::DriveProcessor();
}
