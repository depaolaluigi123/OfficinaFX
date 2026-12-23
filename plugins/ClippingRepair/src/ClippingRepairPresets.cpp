#include "ClippingRepairPresets.h"

#include "ClippingRepairIds.h"

namespace ofx::clippingrepair
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    // quality: 0 = Fast, 1 = Normal, 2 = High
    return {
        { "Default", {} },
        { "Gentle", { { i::quality, 0.0f }, { i::strength, 70.0f } } },
        { "Clipped Master", { { i::threshold, -0.5f }, { i::quality, 2.0f }, { i::outGain, -4.0f } } },
        { "Clipped Voice", { { i::threshold, -1.0f }, { i::quality, 1.0f }, { i::outGain, -3.0f } } },
        { "Heavy Clipping", { { i::threshold, -6.0f }, { i::quality, 2.0f }, { i::outGain, -6.0f } } },
    };
}
} // namespace ofx::clippingrepair
