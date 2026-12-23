#include "ExciterPresets.h"

#include "ExciterIds.h"

namespace ofx::exciter
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Air Lift", { { i::tune, 8000.f }, { i::harmonics, 60.f }, { i::mix, 40.f }, { i::drive, 40.f } } },
        { "Presence", { { i::tune, 3500.f }, { i::harmonics, 45.f }, { i::mix, 35.f }, { i::drive, 50.f } } },
        { "Warm Even", { { i::tune, 2000.f }, { i::harmonics, 40.f }, { i::mix, 30.f }, { i::mode, 1.f } } },
        { "Vocal Shine", { { i::tune, 5000.f }, { i::harmonics, 55.f }, { i::mix, 30.f }, { i::drive, 60.f }, { i::mode, 1.f } } },
        { "Multiband Gentle", { { i::type, 1.f }, { i::bandDrive[2], 20.f }, { i::bandDrive[3], 30.f }, { i::bandDrive[4], 40.f } } },
        { "Wide Air", { { i::type, 1.f }, { i::bandDrive[3], 35.f }, { i::bandDrive[4], 55.f }, { i::bandWidth[3], 130.f }, { i::bandWidth[4], 170.f } } },
        { "Punchy Body", { { i::type, 1.f }, { i::bandDrive[0], 30.f }, { i::bandDrive[1], 45.f }, { i::bandDrive[2], 25.f }, { i::punch, 60.f } } },
    };
}
} // namespace ofx::exciter
