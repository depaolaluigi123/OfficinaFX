#include "BassHarmonicsPresets.h"

#include "BassHarmonicsIds.h"

namespace ofx::bassharmonics
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Small Speaker Lift", { { i::mode, 0.f }, { i::frequency, 110.f }, { i::harmonics, 70.f }, { i::origBass, -6.f } } },
        { "Illusion Only", { { i::mode, 0.f }, { i::frequency, 90.f }, { i::harmonics, 85.f }, { i::origBass, -60.f }, { i::highpass, 2.f } } },
        { "Deep Sub", { { i::mode, 1.f }, { i::frequency, 100.f }, { i::subAmount, 70.f }, { i::subRange, 50.f }, { i::highpass, 1.f } } },
        { "Tight Punch", { { i::mode, 2.f }, { i::frequency, 120.f }, { i::harmonics, 40.f }, { i::subAmount, 40.f }, { i::response, 0.f } } },
        { "Loose Warmth", { { i::mode, 2.f }, { i::frequency, 80.f }, { i::harmonics, 55.f }, { i::harmonicsDecay, 30.f }, { i::subAmount, 55.f }, { i::response, 1.f } } },
        { "Kick Weight", { { i::mode, 1.f }, { i::frequency, 90.f }, { i::subAmount, 60.f }, { i::subRange, 60.f }, { i::subAlign, 2.f }, { i::origBass, -3.f } } },
        { "Sub Monitor", { { i::mode, 1.f }, { i::subAmount, 80.f }, { i::monitor, 2.f } } },
    };
}
} // namespace ofx::bassharmonics
