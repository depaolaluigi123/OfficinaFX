#include "SwellPresets.h"

#include "SwellIds.h"

namespace ofx::swell
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Bowed", { { i::attack, 900.0f }, { i::curve, (float) kSShape }, { i::lookAhead, 8.0f }, { i::release, 250.0f } } },
        { "Soft Pick", { { i::attack, 60.0f }, { i::curve, (float) kExponential }, { i::depth, 80.0f }, { i::lookAhead, 5.0f } } },
        { "Opening Filter",
          { { i::attack, 700.0f }, { i::filter, 75.0f }, { i::resonance, 45.0f }, { i::lookAhead, 6.0f }, { i::output, 2.0f } } },
    };
}
} // namespace ofx::swell
