#include "PlosiveReducerPresets.h"

#include "PlosiveReducerIds.h"

namespace ofx::plosivereducer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Gentle", { { i::sensitivity, 35.0f }, { i::reduction, 10.0f }, { i::recovery, 120.0f } } },
        { "Strong", { { i::sensitivity, 80.0f }, { i::reduction, 28.0f }, { i::recovery, 60.0f } } },
        { "Close Microphone", { { i::sensitivity, 70.0f }, { i::reduction, 24.0f }, { i::frequency, 180.0f }, { i::recovery, 60.0f } } },
        { "Low Voice", { { i::sensitivity, 60.0f }, { i::reduction, 16.0f }, { i::frequency, 100.0f }, { i::recovery, 100.0f } } },
    };
}
} // namespace ofx::plosivereducer
