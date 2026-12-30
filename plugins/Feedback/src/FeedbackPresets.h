#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::feedback
{
std::vector<core::FactoryPreset> makeFactoryPresets();
void registerStrings();
} // namespace ofx::feedback
