#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::analogizer
{
/** Default (intensity 50), Subtle (15), Strong (75), Extreme (100). */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::analogizer
