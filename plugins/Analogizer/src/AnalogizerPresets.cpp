#include "AnalogizerPresets.h"

#include "AnalogizerIds.h"

namespace ofx::analogizer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Subtle", { { i::intensity, 15.0f } } },
        { "Strong", { { i::intensity, 75.0f } } },
        { "Extreme", { { i::intensity, 100.0f } } },
    };
}
} // namespace ofx::analogizer
