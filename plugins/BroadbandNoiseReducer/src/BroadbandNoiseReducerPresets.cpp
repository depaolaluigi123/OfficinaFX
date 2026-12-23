#include "BroadbandNoiseReducerPresets.h"

#include "BroadbandNoiseReducerIds.h"

namespace ofx::broadbandnoisereducer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Light Cleanup", { { i::amount, 25.0f } } },
        { "Strong Cleanup", { { i::amount, 80.0f }, { i::smoothing, 70.0f } } },
        { "Learned Hiss", { { i::mode, (float) kManual }, { i::reduction, 20.0f }, { i::deHiss, 1.0f },
                            { i::hissReduction, 9.0f }, { i::transients, 40.0f } } },
        { "Adaptive Room", { { i::mode, (float) kAdaptive }, { i::reduction, 14.0f }, { i::release, 250.0f },
                             { i::smoothing, 65.0f } } },
        { "Dialogue Clean", { { i::mode, (float) kDialogue }, { i::reduction, 16.0f }, { i::resolution, 3.0f },
                              { i::warmth, 30.0f }, { i::transients, 45.0f } } },
        { "Tape Hiss", { { i::mode, (float) kManual }, { i::reduction, 26.0f }, { i::hfShelfGain, 6.0f },
                         { i::hfShelfFreq, 5000.0f }, { i::resolution, 3.0f } } },
        { "Hear The Noise", { { i::listen, 1.0f } } },
    };
}
} // namespace ofx::broadbandnoisereducer
