#include "StereoRouterPresets.h"

#include "StereoRouterIds.h"

namespace ofx::stereoRouter
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Swap Channels", { { i::leftToLeft, 0.0f }, { i::leftToRight, 100.0f }, { i::rightToLeft, 100.0f }, { i::rightToRight, 0.0f } } },
        { "Mono", { { i::leftToLeft, 50.0f }, { i::leftToRight, 50.0f }, { i::rightToLeft, 50.0f }, { i::rightToRight, 50.0f } } },
        { "Gentle Crossfeed", { { i::leftToLeft, 85.0f }, { i::leftToRight, 15.0f }, { i::rightToLeft, 15.0f }, { i::rightToRight, 85.0f } } },
        { "Headphone Crossfeed", { { i::leftToLeft, 70.0f }, { i::leftToRight, 30.0f }, { i::rightToLeft, 30.0f }, { i::rightToRight, 70.0f } } },
        { "Left To Both", { { i::leftToLeft, 100.0f }, { i::leftToRight, 100.0f }, { i::rightToLeft, 0.0f }, { i::rightToRight, 0.0f } } },
        { "Right To Both", { { i::leftToLeft, 0.0f }, { i::leftToRight, 0.0f }, { i::rightToLeft, 100.0f }, { i::rightToRight, 100.0f } } },
        { "Right Leans Left", { { i::leftToLeft, 100.0f }, { i::leftToRight, 0.0f }, { i::rightToLeft, 30.0f }, { i::rightToRight, 70.0f } } },
    };
}
} // namespace ofx::stereoRouter
