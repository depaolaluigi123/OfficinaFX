#include "BreathReducerPresets.h"

#include "BreathReducerIds.h"

namespace ofx::breathreducer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Gentle", { { i::reduction, -6.0f }, { i::breathThreshold, 65.0f }, { i::fadeIn, 15.0f }, { i::fadeOut, 50.0f } } },
        { "Podcast", { { i::reduction, -15.0f }, { i::energyThreshold, -38.0f }, { i::roomTone, -6.0f } } },
        { "Audiobook", { { i::reduction, -20.0f }, { i::breathThreshold, 55.0f }, { i::roomTone, -3.0f }, { i::fadeOut, 40.0f } } },
        { "Hard Removal", { { i::reduction, -40.0f }, { i::breathThreshold, 35.0f }, { i::fadeIn, 5.0f } } },
        { "Quiet Voice", { { i::energyThreshold, -48.0f }, { i::reduction, -10.0f }, { i::breathThreshold, 60.0f } } },
        { "Hear Breaths", { { i::monitor, 1.0f } } },
        { "Hear Voice", { { i::monitor, 2.0f } } },
    };
}
} // namespace ofx::breathreducer
