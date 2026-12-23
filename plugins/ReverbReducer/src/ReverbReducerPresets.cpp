#include "ReverbReducerPresets.h"

#include "ReverbReducerIds.h"

namespace ofx::reverbreducer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Light Room", { { i::reduce[0], 15.0f }, { i::reduce[1], 30.0f }, { i::reduce[2], 35.0f },
                          { i::smoothing, 60.0f } } },
        { "Dry Voice", { { i::reduce[0], 40.0f }, { i::reduce[1], 70.0f }, { i::reduce[2], 75.0f },
                         { i::xoverLowMid, 200.0f }, { i::smoothing, 55.0f } } },
        { "Hall Tamer", { { i::reduce[0], 50.0f }, { i::reduce[1], 60.0f }, { i::reduce[2], 80.0f },
                          { i::reverbAuto, 0.0f }, { i::reverbTime, 2.5f }, { i::smoothing, 70.0f } } },
        { "Boomy Room", { { i::reduce[0], 85.0f }, { i::reduce[1], 40.0f }, { i::reduce[2], 20.0f },
                          { i::xoverLowMid, 400.0f }, { i::reverbAuto, 0.0f }, { i::reverbTime, 1.2f } } },
        { "Add Air", { { i::reduce[0], 0.0f }, { i::reduce[1], 0.0f }, { i::reduce[2], 0.0f },
                       { i::enhance[2], 45.0f }, { i::enhance[1], 15.0f } } },
        { "Direct Only", { { i::reduce[0], 100.0f }, { i::reduce[1], 100.0f }, { i::reduce[2], 100.0f } } },
        { "Hear The Tail", { { i::listen, (float) kReverbOnly } } },
    };
}
} // namespace ofx::reverbreducer
