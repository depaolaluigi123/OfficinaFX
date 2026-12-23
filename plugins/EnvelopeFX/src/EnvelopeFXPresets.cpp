#include "EnvelopeFXPresets.h"

#include "EnvelopeFXIds.h"

namespace ofx::envelopefx
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Swell Pump", { { i::envLength, 400.0f }, { i::volumeRange, -100.0f } } },
        { "Punch Boost", { { i::envLength, 120.0f }, { i::sensitivity, 60.0f }, { i::volumeRange, 100.0f } } },
        { "Filter Snap", { { i::envLength, 250.0f }, { i::volumeRange, 0.0f }, { i::lowCutRange, 80.0f },
                           { i::lowCutRes, 40.0f } } },
        { "Dark Duck", { { i::envLength, 200.0f }, { i::volumeRange, -80.0f }, { i::highCutRange, 60.0f },
                         { i::highCutRes, 30.0f } } },
        { "Stutter Hits", { { i::envLength, 500.0f }, { i::volumeRange, 0.0f }, { i::glitchRange, 70.0f } } },
        { "Echo Burst", { { i::envLength, 600.0f }, { i::volumeRange, 0.0f }, { i::delayRange, 100.0f },
                          { i::delayTimeFactor, 0.25f }, { i::delayFeedback, 55.0f }, { i::delayHighCut, 5000.0f },
                          { i::mix, 80.0f } } },
        { "Wide Wah", { { i::envLength, 350.0f }, { i::volumeRange, 20.0f }, { i::lowCutRange, 70.0f },
                        { i::lowCutRes, 60.0f }, { i::highCutRange, 40.0f } } },
    };
}
} // namespace ofx::envelopefx
