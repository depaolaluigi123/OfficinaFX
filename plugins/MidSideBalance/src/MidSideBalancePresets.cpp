#include "MidSideBalancePresets.h"

#include "MidSideBalanceIds.h"

namespace ofx::midsidebalance
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Wider Sides", { { i::sides, 3.0f }, { i::center, -1.0f }, { i::low, -100.0f } } },
        { "Tight Bass", { { i::low, -100.0f }, { i::crossoverLow, 180.0f } } },
        { "Punchy Centre", { { i::punch, 60.0f }, { i::center, 1.5f } } },
        { "Remove Centre", { { i::center, -100.0f } } },
        { "Karaoke", { { i::center, -24.0f }, { i::low, -100.0f }, { i::sides, 1.0f } } },
        { "Airy Sides", { { i::sides, 2.0f }, { i::high, 60.0f } } },
        { "Centre Focus", { { i::sides, -6.0f }, { i::center, 1.0f } } },
    };
}
} // namespace ofx::midsidebalance
