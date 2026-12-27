#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::octaver
{
std::vector<core::FactoryPreset> makeFactoryPresets();
void registerStrings();
} // namespace ofx::octaver
