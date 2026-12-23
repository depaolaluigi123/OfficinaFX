#include "TubeCompPresets.h"

#include "TubeCompIds.h"

namespace ofx::tubecomp
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Mix Bus Glue", { { i::thresholdL, 3.5f }, { i::timeConstantL, 4.0f }, { i::character, (float) kGlue },
                            { i::drive, 20.0f }, { i::outputL, 2.0f } } },
        { "Mastering Touch", { { i::thresholdL, 2.0f }, { i::timeConstantL, 5.0f }, { i::inputL, 2.0f },
                               { i::drive, 10.0f } } },
        { "Vocal Warmth", { { i::thresholdL, 4.5f }, { i::timeConstantL, 2.0f }, { i::drive, 45.0f },
                            { i::outputL, 3.0f } } },
        { "Drum Bus Squeeze", { { i::thresholdL, 6.0f }, { i::timeConstantL, 1.0f }, { i::character, (float) kGlue },
                                { i::drive, 30.0f }, { i::mix, 70.0f } } },
        { "Wide Mid Control", { { i::link, (float) kMidSide }, { i::thresholdL, 4.0f }, { i::thresholdR, 1.5f },
                                { i::timeConstantL, 3.0f }, { i::timeConstantR, 3.0f } } },
        { "Slow Leveling", { { i::thresholdL, 3.0f }, { i::timeConstantL, 6.0f }, { i::character, (float) kGlue } } },
        { "Independent Channels", { { i::link, (float) kLeftRight }, { i::thresholdL, 3.0f }, { i::thresholdR, 3.0f },
                                    { i::timeConstantL, 2.0f }, { i::timeConstantR, 2.0f } } },
    };
}
} // namespace ofx::tubecomp
