#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::riaaphonoeq
{
/** Only "Default": this is a utility, the settings are not a matter of taste. */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::riaaphonoeq
