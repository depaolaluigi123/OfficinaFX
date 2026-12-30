#include "FeedbackProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::feedback::FeedbackProcessor();
}
