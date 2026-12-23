#include "SpectrumAnalyzerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::spectrumanalyzer::SpectrumAnalyzerProcessor();
}
