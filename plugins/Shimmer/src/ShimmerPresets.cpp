#include "ShimmerPresets.h"

#include "ShimmerIds.h"

namespace ofx::shimmer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Octave Cloud",
          { { i::decay, 12.0f }, { i::amount, 65.0f }, { i::diffusion, 70.0f }, { i::preDelay, 40.0f }, { i::dampHigh, 40.0f },
            { i::mix, 40.0f } } },
        { "Fifth And Octave",
          { { i::decay, 8.0f }, { i::levelB, 70.0f }, { i::amount, 55.0f }, { i::diffusion, 40.0f }, { i::tone, 40.0f } } },
        { "Dark Descent",
          { { i::pitchA, -12.0f }, { i::decay, 10.0f }, { i::amount, 50.0f }, { i::tone, 20.0f }, { i::dampHigh, 70.0f },
            { i::build, 250.0f } } },
        { "Endless Pad",
          { { i::decay, 45.0f }, { i::size, 1.8f }, { i::amount, 45.0f }, { i::diffusion, 90.0f }, { i::duck, 45.0f },
            { i::modDepth, 80.0f }, { i::mix, 45.0f } } },
    };
}
} // namespace ofx::shimmer
