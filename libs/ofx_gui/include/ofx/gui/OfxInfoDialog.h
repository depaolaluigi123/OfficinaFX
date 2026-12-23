// OfficinaFX - small dialog with the logo, a title, a text and an OK button (About, License). GPLv3.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ofx::gui
{
/** Opens the dialog asynchronously, centred around \p around (may be null). The dialog deletes itself on close. */
void showInfoDialog (const juce::String& title, const juce::String& text, juce::Component* around);
} // namespace ofx::gui
