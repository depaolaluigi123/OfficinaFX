#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::soundgenerator
{
/** Factory presets. None of them lists `on`: loading a preset never switches the generator on. */
std::vector<core::FactoryPreset> makeFactoryPresets();
}
