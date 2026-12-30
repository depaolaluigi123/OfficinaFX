#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::rotary
{
std::vector<core::FactoryPreset> makeFactoryPresets();
void registerStrings();
} // namespace ofx::rotary
