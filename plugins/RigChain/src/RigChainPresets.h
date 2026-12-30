// OfficinaFX Rig Chain - factory presets. GPLv3.
#pragma once

#include <ofx/core/PresetManager.h>

namespace ofx::rigchain
{
/** No preset touches the files. */
std::vector<core::FactoryPreset> makeFactoryPresets();
} // namespace ofx::rigchain
