#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::graphiceq
{
/** Factory presets (English names). The first one is "Default" with no overrides. */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::graphiceq
