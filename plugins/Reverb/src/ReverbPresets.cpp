#include "ReverbPresets.h"

#include "ReverbIds.h"

namespace ofx::reverb
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    using V = std::vector<std::pair<juce::String, float>>;
    auto A = [] (Algorithm a) { return (float) a; };
    auto E = [] (ErModel e) { return (float) e; };
    // Values are real units: seconds, ms, dB, percent (0..100); choices use the item index.
    return {
        { "Default", {} },
        { "Small Wood Room",
          V { { i::algorithm, A (kRoom) }, { i::erModel, E (kErSmallRoom) }, { i::decay, 0.7f }, { i::size, 35.0f },
              { i::preDelay, 5.0f }, { i::highRatio, 0.8f }, { i::earlyLevel, -5.0f }, { i::wetDry, 22.0f } } },
        { "Tight Booth",
          V { { i::algorithm, A (kAmbience) }, { i::erModel, E (kErStudio) }, { i::decay, 0.35f }, { i::size, 25.0f },
              { i::preDelay, 0.0f }, { i::earlyLevel, -2.0f }, { i::wetDry, 18.0f } } },
        { "Live Room",
          V { { i::algorithm, A (kRoom) }, { i::erModel, E (kErLargeRoom) }, { i::decay, 1.3f }, { i::size, 60.0f },
              { i::preDelay, 12.0f }, { i::roomSize, 60.0f }, { i::wetDry, 26.0f } } },
        { "Warm Chamber",
          V { { i::algorithm, A (kChamber) }, { i::erModel, E (kErSmallRoom) }, { i::decay, 1.8f }, { i::size, 50.0f },
              { i::lowRatio, 1.3f }, { i::highRatio, 0.8f }, { i::preDelay, 15.0f }, { i::wetDry, 28.0f } } },
        { "Concert Hall",
          V { { i::algorithm, A (kHall) }, { i::erModel, E (kErHall) }, { i::decay, 2.4f }, { i::size, 62.0f },
              { i::preDelay, 28.0f }, { i::roomSize, 60.0f }, { i::distance, 40.0f }, { i::wetDry, 30.0f } } },
        { "Large Hall",
          V { { i::algorithm, A (kHall) }, { i::erModel, E (kErHall) }, { i::decay, 4.2f }, { i::size, 80.0f },
              { i::preDelay, 40.0f }, { i::lowRatio, 1.2f }, { i::highRatio, 0.75f }, { i::buildup, 80.0f },
              { i::wetDry, 32.0f } } },
        { "Bright Plate",
          V { { i::algorithm, A (kPlate) }, { i::plateType, 0.0f }, { i::erModel, E (kErOff) }, { i::decay, 1.4f },
              { i::size, 45.0f }, { i::damper, 10.0f }, { i::preDelay, 0.0f }, { i::wetDry, 25.0f } } },
        { "Vocal Plate",
          V { { i::algorithm, A (kPlate) }, { i::plateType, 1.0f }, { i::erModel, E (kErOff) }, { i::decay, 2.0f },
              { i::size, 55.0f }, { i::damper, 25.0f }, { i::preDelay, 22.0f }, { i::inLowCut, 150.0f },
              { i::wetDry, 24.0f } } },
        { "Dark Long Plate",
          V { { i::algorithm, A (kPlate) }, { i::plateType, 3.0f }, { i::erModel, E (kErOff) }, { i::decay, 3.5f },
              { i::size, 70.0f }, { i::damper, 40.0f }, { i::wetDry, 30.0f } } },
        { "Cathedral",
          V { { i::algorithm, A (kChurch) }, { i::erModel, E (kErHall) }, { i::decay, 8.5f }, { i::size, 78.0f },
              { i::preDelay, 45.0f }, { i::roomSize, 85.0f }, { i::distance, 55.0f }, { i::wetDry, 35.0f } } },
        { "Spring Tank",
          V { { i::algorithm, A (kSpring) }, { i::erModel, E (kErOff) }, { i::decay, 2.2f }, { i::size, 40.0f },
              { i::diffusion, 70.0f }, { i::density, 55.0f }, { i::drive, 35.0f }, { i::wetDry, 28.0f } } },
        { "Ambient Space",
          V { { i::algorithm, A (kAmbience) }, { i::erModel, E (kErStage) }, { i::decay, 0.9f }, { i::size, 65.0f },
              { i::earlyLevel, -3.0f }, { i::tailLevel, -3.0f }, { i::wetDry, 30.0f } } },
        { "Reverse Swell",
          V { { i::algorithm, A (kReverse) }, { i::erModel, E (kErOff) }, { i::decay, 1.2f }, { i::size, 55.0f },
              { i::preDelay, 0.0f }, { i::wetDry, 50.0f } } },
        { "Gated Drums",
          V { { i::algorithm, A (kGated) }, { i::erModel, E (kErStudio) }, { i::decay, 0.28f }, { i::size, 50.0f },
              { i::diffusion, 90.0f }, { i::density, 90.0f }, { i::wetDry, 40.0f } } },
        { "Non-linear Burst",
          V { { i::algorithm, A (kNonLinear) }, { i::erModel, E (kErSmallRoom) }, { i::decay, 0.6f }, { i::size, 55.0f },
              { i::wetDry, 40.0f } } },
        { "Frozen Pad",
          V { { i::algorithm, A (kHall) }, { i::erModel, E (kErOff) }, { i::decay, 6.0f }, { i::size, 70.0f },
              { i::freeze, 1.0f }, { i::modDepth, 55.0f }, { i::width, 150.0f }, { i::wetDry, 100.0f } } },
        { "Ducked Vocal Hall",
          V { { i::algorithm, A (kHall) }, { i::erModel, E (kErLargeRoom) }, { i::decay, 3.0f }, { i::size, 65.0f },
              { i::dynMode, 1.0f }, { i::dynThr, -28.0f }, { i::dynRange, 14.0f }, { i::dynRecovery, 450.0f },
              { i::preDelay, 35.0f }, { i::wetDry, 36.0f } } },
        { "Slow Bloom",
          V { { i::algorithm, A (kBloom) }, { i::erModel, E (kErOff) }, { i::decay, 4.5f }, { i::size, 72.0f },
              { i::modDepth, 40.0f }, { i::width, 130.0f }, { i::wetDry, 42.0f } } },
        { "Early Digital Hall",
          V { { i::algorithm, A (kVintageDigital) }, { i::erModel, E (kErHall) }, { i::decay, 2.8f }, { i::size, 60.0f },
              { i::preDelay, 25.0f }, { i::wetDry, 32.0f } } },
    };
}
} // namespace ofx::reverb
