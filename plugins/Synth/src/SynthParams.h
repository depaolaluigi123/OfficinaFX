// OfficinaFX Synth - the parameter table. GPLv3.
#pragma once

#include "SynthIds.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace ofx::synth
{
/** The id of each parameter, by index (stored in sessions: never rename). */
const std::array<juce::String, kNumParams>& paramIds();
const juce::String& paramId (int index);

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace ofx::synth
