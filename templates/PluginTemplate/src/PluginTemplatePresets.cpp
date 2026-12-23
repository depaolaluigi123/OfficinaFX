#include "PluginTemplatePresets.h"

#include "PluginTemplateIds.h"

namespace ofx::pluginTemplate
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    // Values are real units (dB here); choices use the item index; parameters not listed keep their default.
    return {
        { "Default", {} },
        { "Warm Boost", { { i::gain, 6.0f }, { i::mode, (float) kSoft } } },
        { "Quiet", { { i::gain, -12.0f } } },
    };
}
} // namespace ofx::pluginTemplate