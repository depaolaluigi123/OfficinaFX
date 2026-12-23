#include "ImpulseResponseLoaderPresets.h"

#include "ImpulseResponseLoaderIds.h"

namespace ofx::impulseresponseloader
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    using V = std::vector<std::pair<juce::String, float>>;
    auto S = [] (Source s) { return (float) s; };
    return {
        { "Default", {} },
        { "Small Room", V { { i::sourceA, S (kSourceSmallRoom) }, { i::mix, 25.0f } } },
        { "Large Hall", V { { i::sourceA, S (kSourceLargeHall) }, { i::preDelay, 25.0f }, { i::mix, 30.0f } } },
        { "Plate", V { { i::sourceA, S (kSourcePlate) }, { i::mix, 28.0f }, { i::lowCut, 120.0f } } },
        { "Guitar Cab 1x12",
          V { { i::sourceA, S (kSourceCab1x12) }, { i::mix, 100.0f }, { i::dryGain, -60.0f }, { i::normalize, 1.0f } } },
        { "Guitar Cab 4x12",
          V { { i::sourceA, S (kSourceCab4x12) }, { i::mix, 100.0f }, { i::dryGain, -60.0f } } },
        { "Guitar Cab 2x10",
          V { { i::sourceA, S (kSourceCab2x10) }, { i::mix, 100.0f }, { i::dryGain, -60.0f } } },
        { "Room to Hall",
          V { { i::sourceA, S (kSourceSmallRoom) }, { i::sourceB, S (kSourceLargeHall) }, { i::crossfadeAB, 50.0f },
              { i::mix, 30.0f } } },
        { "Reverse Hall",
          V { { i::sourceA, S (kSourceLargeHall) }, { i::reverse, 1.0f }, { i::irLength, 60.0f }, { i::mix, 40.0f } } },
    };
}
} // namespace ofx::impulseresponseloader
