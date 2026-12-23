#include "FreqShiftProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::fshift::FrequencyShifterProcessor();
}
