#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::impulseresponseloader
{
/** Factory presets. Names are always English. The first one is "Default" with no overrides. */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::impulseresponseloader
