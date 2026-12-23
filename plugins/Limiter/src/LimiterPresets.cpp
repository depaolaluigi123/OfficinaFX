#include "LimiterPresets.h"

#include "LimiterIds.h"

namespace ofx::limiter
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Transparent Master", { { i::threshold, -3.0f }, { i::ceiling, -1.0f }, { i::release, 80.0f },
                                  { i::autoRelease, (float) kAutoSmooth }, { i::truePeak, 1.0f } } },
        { "Loud Pop", { { i::threshold, -8.0f }, { i::ceiling, -0.5f }, { i::release, 35.0f },
                        { i::autoRelease, (float) kAutoFast }, { i::character, (float) kPunchy }, { i::truePeak, 1.0f },
                        { i::enhance, 20.0f } } },
        { "Warm Glue", { { i::threshold, -5.0f }, { i::ceiling, -0.8f }, { i::release, 120.0f },
                         { i::character, (float) kWarm }, { i::softKnee, 3.0f }, { i::enhance, 35.0f } } },
        { "Drum Bus Safety", { { i::threshold, -4.0f }, { i::ceiling, -2.0f }, { i::release, 15.0f },
                               { i::character, (float) kPunchy } } },
        { "Streaming Ready", { { i::threshold, -6.0f }, { i::ceiling, -1.0f }, { i::release, 60.0f },
                               { i::autoRelease, (float) kAutoSmooth }, { i::truePeak, 1.0f },
                               { i::ditherBits, (float) kDither16 }, { i::ditherShape, (float) kShaped1 } } },
        { "Multiband Master", { { i::mode, (float) kMultiband }, { i::threshold, -5.0f }, { i::ceiling, -1.0f },
                                { i::truePeak, 1.0f }, { i::bandsN, 4.0f }, { i::bandGain[0], 1.0f },
                                { i::bandGain[3], 0.5f }, { i::bandPriority[0], 70.0f }, { i::bandRelease[0], 2.0f },
                                { i::bandRelease[3], 0.5f } } },
        { "Bass Heavy Multiband", { { i::mode, (float) kMultiband }, { i::threshold, -7.0f }, { i::ceiling, -0.5f },
                                    { i::bandsN, 3.0f }, { i::xover[0], 150.0f }, { i::xover[1], 2500.0f },
                                    { i::bandPriority[0], 100.0f }, { i::bandPriority[2], 60.0f },
                                    { i::bandRelease[0], 3.0f }, { i::bandGain[0], -1.0f } } },
    };
}
} // namespace ofx::limiter
