#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::slicer
{
std::vector<core::FactoryPreset> makeFactoryPresets();
void registerStrings();
} // namespace ofx::slicer
