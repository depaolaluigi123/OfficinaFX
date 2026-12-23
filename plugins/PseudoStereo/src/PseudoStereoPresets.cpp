#include "PseudoStereoPresets.h"

#include "PseudoStereoIds.h"

namespace ofx::pseudostereo
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Gentle Spread", { { i::spread, 35.0f }, { i::density, 4.0f }, { i::lfSpread, 60.0f } } },
        { "Dense Comb", { { i::spread, 80.0f }, { i::density, 12.0f }, { i::centerFreq, 350.0f } } },
        { "Slow Sweep", { { i::spread, 70.0f }, { i::sweeps, 60.0f }, { i::density, 8.0f } } },
        { "Low-High Split", { { i::mode, (float) kBandSplit }, { i::spread, 80.0f }, { i::centerFreq, 700.0f }, { i::shape, 30.0f } } },
        { "Soft Split", { { i::mode, (float) kBandSplit }, { i::spread, 50.0f }, { i::shape, 100.0f }, { i::lfSpread, 50.0f } } },
        { "Cross Delay", { { i::mode, (float) kCombBandSplit }, { i::delay, 12.0f }, { i::spread, 75.0f }, { i::xFeed, 30.0f } } },
        { "Vocal Width", { { i::spread, 45.0f }, { i::lfSpread, 80.0f }, { i::centerFreq, 900.0f }, { i::density, 5.0f } } },
    };
}
} // namespace ofx::pseudostereo
