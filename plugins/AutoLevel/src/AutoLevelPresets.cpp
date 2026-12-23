#include "AutoLevelPresets.h"

#include "AutoLevelIds.h"

namespace ofx::autolevel
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Lead Vocal", { { i::target, -20.f }, { i::rangeMin, -9.f }, { i::rangeMax, 9.f }, { i::speed, (float) kMedium },
                          { i::sensitivity, 30.f } } },
        { "Vocal Smooth", { { i::target, -22.f }, { i::rangeMin, -6.f }, { i::rangeMax, 6.f }, { i::speed, (float) kSlow },
                            { i::sensitivity, 25.f } } },
        { "Vocal Tight", { { i::target, -18.f }, { i::rangeMin, -12.f }, { i::rangeMax, 12.f }, { i::speed, (float) kFast },
                           { i::sensitivity, 40.f } } },
        { "Bass Steady", { { i::target, -20.f }, { i::rangeMin, -8.f }, { i::rangeMax, 8.f }, { i::speed, (float) kMedium },
                           { i::mode, (float) kBass }, { i::sensitivity, 35.f } } },
        { "Follow The Music", { { i::target, -24.f }, { i::rangeMin, -10.f }, { i::rangeMax, 10.f },
                                { i::musicSensitivity, 70.f }, { i::speed, (float) kSlow } } },
        { "Podcast Voice", { { i::target, -16.f }, { i::rangeMin, -12.f }, { i::rangeMax, 15.f },
                             { i::speed, (float) kMedium }, { i::sensitivity, 45.f } } },
    };
}
} // namespace ofx::autolevel
