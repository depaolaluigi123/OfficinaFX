#include "StereoWidthPresets.h"

#include "StereoWidthIds.h"

namespace ofx::stereowidth
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Wide", { { i::width, 160.0f }, { i::monoBelow, 100.0f } } },
        { "Narrow", { { i::width, 60.0f } } },
        { "Mono Bass", { { i::monoBelow, 150.0f }, { i::width, 120.0f } } },
        { "Low Width Bass", { { i::mode, (float) kModeLowWidth }, { i::shuffle, 170.0f }, { i::shuffleFreq, 300.0f }, { i::bassTrim, -2.0f } } },
        { "Haas Air", { { i::mode, (float) kHaasSpread }, { i::mix, 60.0f }, { i::spreadLow, 10.0f }, { i::spreadMid, 60.0f }, { i::spreadHigh, 100.0f }, { i::monoBelow, 120.0f } } },
        { "Mid Focus", { { i::midGain, 3.0f }, { i::sideGain, -3.0f } } },
        { "Tilted Left", { { i::asymmetry, -40.0f }, { i::rotation, 8.0f } } },
    };
}
} // namespace ofx::stereowidth
