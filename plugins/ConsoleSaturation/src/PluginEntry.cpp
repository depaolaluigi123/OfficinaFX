#include "ConsoleSaturationProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::consolesaturation::ConsoleSaturationProcessor();
}
