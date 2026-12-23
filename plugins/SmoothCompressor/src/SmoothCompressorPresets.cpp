#include "SmoothCompressorPresets.h"

#include "SmoothCompressorIds.h"

namespace ofx::smoothcompressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Vocal Smooth", { { i::threshold, -20.0f }, { i::ratio, 3.0f }, { i::attack, 8.0f }, { i::release, 180.0f },
                            { i::character, (float) kOptoChar }, { i::autoMakeup, 1.0f } } },
        { "Drum Punch", { { i::threshold, -16.0f }, { i::ratio, 4.0f }, { i::attack, 15.0f }, { i::release, 90.0f },
                          { i::punch, 70.0f }, { i::tone, (float) kWarm } } },
        { "Bus Glue", { { i::threshold, -14.0f }, { i::ratio, 2.0f }, { i::attack, 30.0f }, { i::autoRelease, 1.0f },
                        { i::character, (float) kOptoChar }, { i::autoMakeup, 1.0f }, { i::analog, 20.0f } } },
        { "Guitar Even", { { i::threshold, -22.0f }, { i::ratio, 3.5f }, { i::attack, 6.0f }, { i::release, 220.0f },
                           { i::makeup, 4.0f }, { i::simple, 1.0f } } },
        { "Tempo Pump", { { i::threshold, -24.0f }, { i::ratio, 6.0f }, { i::attack, 2.0f }, { i::releaseSync, 3.0f },
                          { i::tone, (float) kWarm } } },
        { "Safe Master", { { i::threshold, -10.0f }, { i::ratio, 1.8f }, { i::attack, 40.0f }, { i::release, 300.0f },
                           { i::limiter, 1.0f }, { i::character, (float) kOptoChar } } },
        { "Parallel Crush", { { i::threshold, -34.0f }, { i::ratio, 12.0f }, { i::attack, 1.0f }, { i::release, 120.0f },
                              { i::mix, 35.0f }, { i::autoMakeup, 1.0f }, { i::analog, 30.0f } } },
    };
}
} // namespace ofx::smoothcompressor
