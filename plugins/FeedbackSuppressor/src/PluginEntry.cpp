#include "FeedbackSuppressorProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::feedbacksuppressor::FeedbackSuppressorProcessor();
}
