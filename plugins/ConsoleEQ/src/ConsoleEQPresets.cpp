#include "ConsoleEQPresets.h"

#include "ConsoleEQIds.h"

namespace ofx::consoleeq
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Vocal Sheen", { { i::hpf, 90.0f }, { i::lmfFreq, 400.0f }, { i::lmfGain, -3.0f }, { i::hmfFreq, 3500.0f }, { i::hmfGain, 3.0f }, { i::hfFreq, 10000.0f }, { i::hfGain, 4.0f } } },
        { "Kick Weight", { { i::flavour, (float) kGainDependentQ }, { i::lfFreq, 60.0f }, { i::lfGain, 5.0f }, { i::lfBell, 1.0f }, { i::lmfFreq, 300.0f }, { i::lmfGain, -5.0f }, { i::lmfQ, 1.5f }, { i::hmfFreq, 4000.0f }, { i::hmfGain, 3.0f }, { i::analog, 30.0f } } },
        { "Bass Tidy", { { i::hpf, 35.0f }, { i::lfFreq, 90.0f }, { i::lfGain, 3.0f }, { i::lmfFreq, 250.0f }, { i::lmfGain, -4.0f }, { i::hmfFreq, 1200.0f }, { i::hmfGain, 2.0f } } },
        { "Air And Space", { { i::flavour, (float) kConstantQ }, { i::hfFreq, 12000.0f }, { i::hfGain, 6.0f }, { i::lpf, 24000.0f }, { i::hmfFreq, 6000.0f }, { i::hmfGain, 2.0f }, { i::hmfQ, 0.7f } } },
        { "Guitar Bite", { { i::hpf, 80.0f }, { i::lfFreq, 120.0f }, { i::lfGain, -2.0f }, { i::hmfFreq, 2500.0f }, { i::hmfGain, 4.0f }, { i::hmfQ, 1.2f }, { i::lpf, 12000.0f }, { i::analog, 20.0f } } },
        { "Lo-Fi Radio", { { i::hpf, 300.0f }, { i::lpf, 5000.0f }, { i::hmfFreq, 1800.0f }, { i::hmfGain, 5.0f }, { i::hmfQ, 2.0f }, { i::analog, 60.0f } } },
    };
}
} // namespace ofx::consoleeq
