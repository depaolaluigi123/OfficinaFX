#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::reverb
{
/** Factory presets. Names are always English. The first one is "Default" with no overrides. */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::reverb
