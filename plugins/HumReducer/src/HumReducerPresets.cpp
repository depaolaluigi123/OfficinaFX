#include "HumReducerPresets.h"

#include "HumReducerIds.h"

namespace ofx::humreducer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Mains 50 Hz", { { i::frequency, 50.0f }, { i::harmonics, 8.0f } } },
        { "Mains 60 Hz", { { i::frequency, 60.0f }, { i::harmonics, 8.0f } } },
        { "Buzz 60 Hz", { { i::frequency, 60.0f }, { i::harmonics, 16.0f }, { i::q, 6.0f }, { i::slope, -1.0f } } },
        { "Auto Track", { { i::autoFreq, 1.0f }, { i::harmonics, 6.0f }, { i::sensitivity, 60.0f } } },
        { "Odd Harmonics Only", { { i::includeEven, 0.0f }, { i::harmonics, 12.0f } } },
        { "Adaptive 50 Hz", { { i::filterType, 1.0f }, { i::harmonics, 8.0f }, { i::q, 12.0f } } },
        { "Hum Plus Rumble", { { i::hpfOn, 1.0f }, { i::hpfFreq, 70.0f }, { i::hpfSlope, 1.0f } } },
        { "Hear The Hum", { { i::listen, 1.0f } } },
    };
}
} // namespace ofx::humreducer
