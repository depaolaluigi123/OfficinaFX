#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::swell
{
std::vector<core::FactoryPreset> makeFactoryPresets();
void registerStrings();
} // namespace ofx::swell
