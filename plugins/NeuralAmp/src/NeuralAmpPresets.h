// Officina Neural Amp - factory presets (names are always English). They never change the loaded files.
#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::neuralAmp
{
std::vector<core::FactoryPreset> makeFactoryPresets();
}
