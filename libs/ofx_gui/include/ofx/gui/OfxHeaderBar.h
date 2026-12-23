// OfficinaFX - common header: names, preset selector, Mono, Bypass, menu. GPLv3.
#pragma once

#include <ofx/core/PresetManager.h>
#include <ofx/gui/OfxControls.h>

namespace ofx::gui
{
class OfxHeaderBar : public juce::Component, private LanguageAware
{
public:
    OfxHeaderBar (APVTS& state, core::PresetManager& presets, const juce::String& pluginName, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Rebuilds the preset list (after saving) and shows the current preset name. */
    void refreshPresetList();

private:
    void languageChanged() override;
    void showMenu();
    void promptSavePreset();

    core::PresetManager& presets;
    juce::String pluginName;
    int titleWidth = 220; // room left for the plugin name by resized()
    juce::Colour accent;

    juce::ArrowButton previous { "previous", 0.5f, theme::textDim };
    juce::ArrowButton next { "next", 0.0f, theme::textDim };
    juce::ComboBox presetBox;
    juce::TextButton saveButton;
    juce::TextButton menuButton;
    OfxToggle mono, bypass;
};
} // namespace ofx::gui

