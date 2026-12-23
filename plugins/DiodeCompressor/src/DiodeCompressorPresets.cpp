#include "DiodeCompressorPresets.h"

#include "DiodeCompressorIds.h"

namespace ofx::diodecompressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Vocal Control", { { i::compress, 45.0f }, { i::ratio, 4.0f }, { i::attack, 4.0f }, { i::releaseComp, 250.0f },
                             { i::deEss, (float) k6k }, { i::output, 3.0f } } },
        { "Tame Sibilance", { { i::compress, 55.0f }, { i::ratio, 6.0f }, { i::attack, 0.6f }, { i::releaseComp, 120.0f },
                              { i::deEss, (float) k8k }, { i::output, 2.0f } } },
        { "Drum Smash", { { i::compress, 60.0f }, { i::ratio, 10.0f }, { i::attack, 2.0f }, { i::releaseComp, 150.0f },
                          { i::analog, 40.0f }, { i::mix, 60.0f } } },
        { "Bus Safety", { { i::compress, 25.0f }, { i::ratio, 2.0f }, { i::attack, 10.0f }, { i::releaseComp, 500.0f },
                          { i::limit, 1.0f }, { i::limitLevel, -1.0f }, { i::releaseLimit, 150.0f } } },
        { "Loud Guitar", { { i::input, 4.0f }, { i::compress, 50.0f }, { i::ratio, 8.0f }, { i::analog, 55.0f },
                           { i::limit, 1.0f }, { i::limitLevel, -4.0f } } },
        { "Bass Squash", { { i::compress, 65.0f }, { i::ratio, 12.0f }, { i::attack, 8.0f }, { i::releaseComp, 400.0f },
                           { i::analog, 25.0f }, { i::output, 4.0f } } },
        { "Brickwall Peaks", { { i::compress, 0.0f }, { i::limit, 1.0f }, { i::limitLevel, -6.0f }, { i::releaseLimit, 80.0f },
                               { i::input, 6.0f } } },
    };
}
} // namespace ofx::diodecompressor
