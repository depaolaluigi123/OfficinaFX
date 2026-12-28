// OfficinaFX Rig Chain - parameter and state ids. GPLv3.
#pragma once

#include <juce_core/juce_core.h>

namespace ofx::rigchain
{
inline constexpr int kPlaces = 16;             ///< most pedal places of a section
inline constexpr int kDefaultPlaces = 8;       ///< places of a new section
inline constexpr int kPositions = 2 * kPlaces; ///< 0..15 before the amp, 16..31 in the send / return

namespace ids
{
inline constexpr const char* ampOn = "ampOn";
inline constexpr const char* ampGain = "ampGain";
inline constexpr const char* ampBass = "ampBass";
inline constexpr const char* ampMid = "ampMid";
inline constexpr const char* ampTreble = "ampTreble";
inline constexpr const char* ampLevel = "ampLevel";
inline constexpr const char* ampEqOn = "ampEqOn";

/** "pre1" .. "pre16", "loop1" .. "loop16". */
inline juce::String place (int position)
{
    return (position < kPlaces ? "pre" : "loop") + juce::String (position % kPlaces + 1);
}
inline juce::String type (int position) { return place (position) + ".type"; }
inline juce::String on (int position) { return place (position) + ".on"; }
inline juce::String knob (int position, int k) { return place (position) + ".k" + juce::String (k + 1); }

/** State properties with the file paths (an underscore: a dot is not valid in a juce::Identifier). */
inline juce::Identifier namFile (int position) { return place (position) + "_nam"; }
/** Size of the editor window, kept with the session (not a parameter, not part of presets). */
inline const juce::Identifier editorWidth { "editor_width" }, editorHeight { "editor_height" };
inline const juce::Identifier ampFile { "amp_nam" };
inline const juce::Identifier cabFile { "cab_file" };

/** State properties of the chain: its version and the number of places chosen for each section. */
inline juce::Identifier places (int section) { return section == 0 ? "pre_places" : "loop_places"; }
} // namespace ids
} // namespace ofx::rigchain
