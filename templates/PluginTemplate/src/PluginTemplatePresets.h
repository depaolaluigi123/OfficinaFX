#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::pluginTemplate
{
/** Factory presets. Names are always English. The first one should be "Default" with no overrides. */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::pluginTemplate