#include "UpwardDownwardCompressorPresets.h"

#include "UpwardDownwardCompressorIds.h"

namespace ofx::upwarddownwardcompressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Vocal Even", { { i::lowLevel, 45.f }, { i::lowThr, -38.f }, { i::highLevel, 35.f }, { i::highThr, -14.f },
                          { i::leveler, 1.f }, { i::levelerSpeed, (float) kSlow }, { i::gateThr, -62.f } } },
        { "Spoken Word", { { i::lowLevel, 60.f }, { i::lowThr, -36.f }, { i::highLevel, 40.f }, { i::highThr, -16.f },
                           { i::leveler, 1.f }, { i::levelerSpeed, (float) kMedium }, { i::gateThr, -58.f } } },
        { "Bring Up Details", { { i::lowLevel, 80.f }, { i::lowThr, -30.f }, { i::gateThr, -66.f } } },
        { "Tame Peaks", { { i::highLevel, 70.f }, { i::highThr, -10.f }, { i::ceiling, -1.f } } },
        { "Podcast Loud", { { i::lowLevel, 55.f }, { i::lowThr, -34.f }, { i::highLevel, 55.f }, { i::highThr, -12.f },
                            { i::leveler, 1.f }, { i::levelerSpeed, (float) kFast }, { i::outGain, 3.f },
                            { i::ceiling, -1.f }, { i::gateThr, -56.f } } },
        { "Gentle Glue", { { i::lowLevel, 20.f }, { i::lowThr, -42.f }, { i::highLevel, 20.f }, { i::highThr, -18.f } } },
    };
}
} // namespace ofx::upwarddownwardcompressor
