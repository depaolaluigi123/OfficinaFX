#include "LoudnessMeterProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::loudnessmeter::LoudnessMeterProcessor();
}
