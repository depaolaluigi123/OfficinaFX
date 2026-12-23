#include "CompressorGatePresets.h"

#include "CompressorGateEngine.h"
#include "CompressorGateIds.h"

namespace ofx::compressorgate
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    std::vector<core::FactoryPreset> presets;

    presets.push_back ({ "Default", {} });

    presets.push_back ({ "Gentle Leveling",
                         { { i::threshold, -20.0f }, { i::ratio, 2.0f }, { i::knee, 12.0f }, { i::attack, 10.0f },
                           { i::release, 200.0f }, { i::autoRelease, 50.0f }, { i::autoMakeup, 1.0f } } });

    presets.push_back ({ "Punchy Drums",
                         { { i::threshold, -16.0f }, { i::ratio, 4.0f }, { i::knee, 4.0f }, { i::attack, 15.0f },
                           { i::release, 80.0f }, { i::mix, 70.0f } } });

    presets.push_back ({ "Bus Glue",
                         { { i::threshold, -10.0f }, { i::ratio, 1.8f }, { i::knee, 10.0f }, { i::attack, 25.0f },
                           { i::release, 300.0f }, { i::autoRelease, 60.0f } } });

    presets.push_back ({ "Brickwall-ish",
                         { { i::threshold, -6.0f }, { i::ratio, 50.0f }, { i::knee, 0.0f }, { i::attack, 0.05f },
                           { i::release, 50.0f }, { i::lookahead, 1.0f } } });

    presets.push_back ({ "Sibilance Tamer",
                         { { i::filterMode, (float) kSplit }, { i::filterType, (float) kBandPass },
                           { i::filterFreq, 6500.0f }, { i::filterQ, 2.0f }, { i::threshold, -30.0f },
                           { i::ratio, 6.0f }, { i::attack, 0.5f }, { i::release, 60.0f } } });

    presets.push_back ({ "Noise Gate",
                         { { i::compOn, 0.0f }, { i::gateOn, 1.0f }, { i::gateOpen, -45.0f }, { i::gateClose, -52.0f },
                           { i::gateRange, -80.0f }, { i::gateHold, 40.0f }, { i::gateRelease, 120.0f } } });

    presets.push_back ({ "Soft Expander",
                         { { i::compOn, 0.0f }, { i::gateOn, 1.0f }, { i::gateMode, (float) kExpander },
                           { i::gateOpen, -40.0f }, { i::expRatio, 2.0f }, { i::gateRange, -30.0f } } });

    return presets;
}
} // namespace ofx::compressorgate
