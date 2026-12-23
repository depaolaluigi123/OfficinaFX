#include "TunerPresets.h"

#include "TunerIds.h"

namespace ofx::tuner
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Guitar", { { i::tuning, (float) kGuitar } } },
        { "Bass", { { i::tuning, (float) kBass4 } } },
        { "Muted Guitar", { { i::tuning, (float) kGuitar }, { i::mute, 1.0f } } },
    };
}
} // namespace ofx::tuner
