#include "ProportionalEQPresets.h"

#include "ProportionalEQIds.h"

namespace ofx::proportionaleq
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Air Lift", { { i::layout, (float) kThreeBand }, { i::hf3Freq, 2.0f }, { i::hf3Gain, 6.0f }, { i::mf3Freq, 4.0f }, { i::mf3Gain, 2.0f } } },
        { "Warm Low End", { { i::layout, (float) kThreeBand }, { i::lf3Freq, 1.0f }, { i::lf3Gain, 6.0f }, { i::hf3Freq, 0.0f }, { i::hf3Gain, -2.0f }, { i::analog, 25.0f } } },
        { "Vocal Presence", { { i::layout, (float) kFourBand }, { i::lf4Freq, 5.0f }, { i::lf4Gain, -4.0f }, { i::lmf4Freq, 3.0f }, { i::lmf4Gain, -2.0f },
                              { i::hmf4Freq, 2.0f }, { i::hmf4Gain, 4.0f }, { i::hf4Freq, 2.0f }, { i::hf4Gain, 4.0f } } },
        { "Drum Punch", { { i::layout, (float) kFourBand }, { i::lf4Freq, 3.0f }, { i::lf4Gain, 6.0f }, { i::lf4Peak, 1.0f }, { i::lmf4Freq, 4.0f }, { i::lmf4Gain, -6.0f },
                          { i::hmf4Freq, 3.0f }, { i::hmf4Gain, 4.0f }, { i::hf4Freq, 3.0f }, { i::hf4Gain, 2.0f }, { i::analog, 40.0f } } },
        { "Smile Curve", { { i::layout, (float) kGraphic }, { i::gr[0], 6.0f }, { i::gr[1], 4.0f }, { i::gr[2], 2.0f }, { i::gr[4], -2.0f }, { i::gr[5], -2.0f },
                           { i::gr[7], 2.0f }, { i::gr[8], 4.0f }, { i::gr[9], 6.0f } } },
        { "Mid Focus", { { i::layout, (float) kThreeBand }, { i::bandLimit, 1.0f }, { i::mf3Freq, 3.0f }, { i::mf3Gain, 8.0f }, { i::lf3Gain, -8.0f }, { i::hf3Gain, -8.0f } } },
    };
}
} // namespace ofx::proportionaleq
