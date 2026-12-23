#include "ClickReducerPresets.h"

#include "ClickReducerIds.h"

namespace ofx::clickreducer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Gentle Clicks", { { i::clickThr, 24.0f }, { i::clickSens, 30.0f }, { i::shape, 30.0f } } },
        { "Record Clean-up",
          { { i::popOn, 1.0f }, { i::clickThr, 16.0f }, { i::clickSens, 60.0f }, { i::crackleOn, 1.0f },
            { i::crackleThr, 14.0f }, { i::reduction, 80.0f }, { i::shape, 60.0f } } },
        { "Heavy Crackle",
          { { i::crackleOn, 1.0f }, { i::crackleThr, 10.0f }, { i::crackleSens, 70.0f }, { i::reduction, 100.0f },
            { i::clickThr, 14.0f } } },
        { "Spoken Word",
          { { i::dialogue, 1.0f }, { i::voiceThr, 50.0f }, { i::clickThr, 18.0f }, { i::lowFreq, 120.0f },
            { i::crackleOn, 1.0f }, { i::reduction, 60.0f } } },
        { "Pops Only", { { i::popOn, 1.0f }, { i::clickOn, 0.0f }, { i::popThr, 14.0f }, { i::popSens, 60.0f } } },
        { "Hear What Is Removed", { { i::crackleOn, 1.0f }, { i::monitor, 1.0f } } },
    };
}
} // namespace ofx::clickreducer
