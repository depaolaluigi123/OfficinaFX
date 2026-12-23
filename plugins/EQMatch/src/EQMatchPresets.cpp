#include "EQMatchPresets.h"

#include "EQMatchIds.h"

namespace ofx::eqmatch
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Half Way", { { i::amount, 50.0f } } },
        { "Gentle Broad", { { i::amount, 80.0f }, { i::smoothing, 85.0f }, { i::maxGain, 6.0f } } },
        { "Detailed", { { i::smoothing, 8.0f }, { i::maxGain, 18.0f }, { i::lowFreq, 30.0f } } },
        { "Low Latency", { { i::phase, (float) kMinimum }, { i::smoothing, 55.0f } } },
    };
}
} // namespace ofx::eqmatch
