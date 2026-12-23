// OfficinaFX - the logo, embedded as SVG, and the helpers to draw or render it. GPLv3.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ofx::gui
{
/** The logo as a vector drawable (empty pointer if the embedded SVG cannot be parsed). */
std::unique_ptr<juce::Drawable> createLogoDrawable();

/** The logo rendered to a square ARGB image of the given size in pixels. */
juce::Image renderLogoImage (int size);

/** Gives the folder and its parent the OfficinaFX icon (best effort, once; skipped if already done).
    Linux: .directory + hidden PNG; Windows: desktop.ini + .ico; macOS: not supported (needs Objective-C). */
void applyFolderIcon (const juce::File& folder);
} // namespace ofx::gui
