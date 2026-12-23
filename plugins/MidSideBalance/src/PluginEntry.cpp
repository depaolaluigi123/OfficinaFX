#include "MidSideBalanceProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ofx::midsidebalance::MidSideBalanceProcessor();
}
