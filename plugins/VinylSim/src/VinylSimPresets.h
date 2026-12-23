#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::vinylsim
{
/** Factory presets. Names are always English. The first one should be "Default" with no overrides. */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::vinylsim