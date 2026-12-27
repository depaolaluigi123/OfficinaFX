#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::shimmer
{
std::vector<core::FactoryPreset> makeFactoryPresets();
void registerStrings();
} // namespace ofx::shimmer
