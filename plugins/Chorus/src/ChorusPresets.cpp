#include "ChorusPresets.h"

#include "ChorusIds.h"

namespace ofx::chorus
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Slow And Wide",
          { { i::voices, 3.0f }, { i::rate, 0.18f }, { i::depth, 65.0f }, { i::delay, 14.0f }, { i::width, 100.0f },
            { i::mix, 45.0f } } },
        { "Subtle Vocal",
          { { i::voices, 2.0f }, { i::rate, 0.45f }, { i::depth, 22.0f }, { i::delay, 12.0f }, { i::width, 70.0f },
            { i::lowCut, 160.0f }, { i::tone, 9000.0f }, { i::mix, 28.0f } } },
        { "Twelve Strings",
          { { i::voices, 4.0f }, { i::rate, 0.9f }, { i::depth, 30.0f }, { i::delay, 11.0f }, { i::width, 100.0f },
            { i::lowCut, 90.0f }, { i::tone, 14000.0f }, { i::mix, 38.0f } } },
        { "Ensemble",
          { { i::mode, (float) kEnsemble }, { i::rate, 0.5f }, { i::depth, 55.0f }, { i::delay, 12.0f },
            { i::width, 100.0f }, { i::mix, 50.0f } } },
        { "Dense Ensemble",
          { { i::mode, (float) kEnsemble }, { i::rate, 0.8f }, { i::depth, 85.0f }, { i::delay, 16.0f },
            { i::width, 90.0f }, { i::lowCut, 80.0f }, { i::tone, 8000.0f }, { i::mix, 60.0f } } },
        { "Mono Safe",
          { { i::voices, 2.0f }, { i::rate, 0.5f }, { i::depth, 30.0f }, { i::delay, 9.0f }, { i::width, 25.0f },
            { i::lowCut, 150.0f }, { i::mix, 30.0f } } },
    };
}
} // namespace ofx::chorus
