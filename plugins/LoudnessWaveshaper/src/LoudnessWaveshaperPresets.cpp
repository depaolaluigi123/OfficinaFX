#include "LoudnessWaveshaperPresets.h"

#include "LoudnessWaveshaperIds.h"

namespace ofx::loudnesswaveshaper
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Subtle Lift", { { i::effect, 25.f }, { i::curve, -20.f } } },
        { "Master Density", { { i::inGain, 2.f }, { i::effect, 45.f }, { i::curve, -10.f }, { i::bandSplit, 1.f } } },
        { "Loud And Round", { { i::inGain, 4.f }, { i::effect, 70.f }, { i::curve, 25.f } } },
        { "Drum Bus Body", { { i::inGain, 3.f }, { i::effect, 60.f }, { i::curve, -35.f }, { i::bandSplit, 1.f } } },
        { "Vocal Presence", { { i::inGain, 1.f }, { i::effect, 35.f }, { i::curve, -45.f } } },
        { "Full Lift", { { i::inGain, 6.f }, { i::effect, 100.f }, { i::curve, 0.f }, { i::outGain, -3.f } } },
        { "Soft Peaks", { { i::effect, 55.f }, { i::curve, 50.f } } },
    };
}
} // namespace ofx::loudnesswaveshaper
