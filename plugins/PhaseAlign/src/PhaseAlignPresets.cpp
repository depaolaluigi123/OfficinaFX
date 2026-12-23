#include "PhaseAlignPresets.h"

#include "PhaseAlignIds.h"

namespace ofx::phasealign
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Polarity Check", { { i::bPhaseFlip, 1.0f }, { i::monitor, (float) kMonSum } } },
        { "Close and Room Mic", { { i::bDelay, 8.0f }, { i::monitor, (float) kMonSum } } },
        { "Top and Bottom Mic", { { i::bPhaseFlip, 1.0f }, { i::bDelay, 0.4f }, { i::monitor, (float) kMonSum } } },
        { "Difference View", { { i::monitor, (float) kMonDiff } } },
        { "Sub Top 80 Hz", { { i::mode, (float) kSubTop }, { i::xover, 80.0f }, { i::subDelayL, 2.5f }, { i::subDelayR, 2.5f } } },
        { "Sub Top 120 Hz Flip", { { i::mode, (float) kSubTop }, { i::xover, 120.0f }, { i::subPhaseL, 1.0f }, { i::subPhaseR, 1.0f }, { i::subDelayL, 4.0f }, { i::subDelayR, 4.0f } } },
        { "Phase Rotation", { { i::aApType1, (float) kAp2nd }, { i::aApFreq1, 180.0f }, { i::aApQ1, 0.9f }, { i::monitor, (float) kMonA } } },
    };
}
} // namespace ofx::phasealign
