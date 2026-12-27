#include "SlicerPresets.h"

#include "SlicerIds.h"

namespace ofx::slicer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    core::FactoryPreset moving { "Moving Filter", { { i::pattern, (float) kCustom }, { i::filterOn, 1.0f }, { i::panOn, 1.0f },
                                                    { i::resonance, 45.0f }, { i::gate, 90.0f } } };
    for (int s = 0; s < kSteps; ++s)
    {
        moving.values.push_back ({ ids::step (i::filter, s), 35.0f + (float) ((s * 5) % 16) * 4.0f });
        moving.values.push_back ({ ids::step (i::pan, s), (s % 4 < 2 ? 1.0f : -1.0f) * 60.0f });
    }
    return {
        { "Default", {} },
        { "Eighth Pulse", { { i::pattern, 1.0f }, { i::attack, 15.0f }, { i::release, 40.0f } } },
        { "Swung Groove", { { i::pattern, 4.0f }, { i::swing, 40.0f }, { i::accent, 4.0f }, { i::depth, 90.0f } } },
        moving,
    };
}
} // namespace ofx::slicer
