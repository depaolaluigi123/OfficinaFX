#include "RotarySpeakerPresets.h"

#include "RotarySpeakerIds.h"

namespace ofx::rotary
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Fast Organ", { { i::speed, (float) kFast }, { i::drive, 35.0f }, { i::cabinet, 40.0f } } },
        { "Gentle Guitar",
          { { i::drive, 10.0f }, { i::distance, 55.0f }, { i::cabinet, 25.0f }, { i::mix, 60.0f }, { i::hornDepth, 70.0f } } },
        { "Overdriven Cabinet",
          { { i::drive, 75.0f }, { i::tone, -3.0f }, { i::cabinet, 70.0f }, { i::distance, 15.0f }, { i::output, -2.0f } } },
        { "Wide Room",
          { { i::distance, 80.0f }, { i::angle, 180.0f }, { i::cabinet, 55.0f }, { i::hornAccel, 0.8f }, { i::drumAccel, 3.0f },
            { i::hornDecel, 0.8f }, { i::drumDecel, 3.0f } } },
    };
}
} // namespace ofx::rotary
