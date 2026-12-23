#include "ResonanceSuppressorPresets.h"

#include "ResonanceSuppressorIds.h"

namespace ofx::resonancesuppressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        // light touch: only the clearest resonances, a little at a time
        { "Gentle", { { i::depth, 30.0f }, { i::selectivity, 70.0f }, { i::sharpness, 40.0f }, { i::attack, 25.0f },
                      { i::release, 200.0f } } },
        // sting in the upper mids and the "s" region of a voice
        { "Harsh Vocal", { { i::depth, 60.0f }, { i::sharpness, 60.0f }, { i::selectivity, 40.0f }, { i::attack, 8.0f },
                           { i::release, 100.0f }, { i::lowFreq, 1500.0f }, { i::highFreq, 9000.0f } } },
        // metallic ring of cymbals and overheads: many rings side by side, so they must not protect each other
        { "Cymbals", { { i::notes, 0.0f }, { i::depth, 55.0f }, { i::sharpness, 35.0f }, { i::selectivity, 45.0f }, { i::attack, 10.0f },
                       { i::release, 200.0f }, { i::lowFreq, 2000.0f }, { i::highFreq, 16000.0f } } },
        // ringing modes of a small room, low and low-mid, slow
        { "Room Ring", { { i::notes, 0.0f }, { i::depth, 70.0f }, { i::sharpness, 80.0f }, { i::selectivity, 55.0f }, { i::attack, 25.0f },
                         { i::release, 400.0f }, { i::lowFreq, 80.0f }, { i::highFreq, 3000.0f } } },
        { "Strong", { { i::depth, 100.0f }, { i::sharpness, 60.0f }, { i::selectivity, 35.0f }, { i::attack, 8.0f },
                      { i::release, 150.0f } } },
    };
}
} // namespace ofx::resonancesuppressor
