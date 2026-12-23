// OfficinaFX - labelled parameter controls (knob, toggle, choice) and panel. GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>
#include <ofx/gui/ValueEntry.h>

#include <juce_audio_processors/juce_audio_processors.h>

namespace ofx::gui
{
using APVTS = juce::AudioProcessorValueTreeState;

/** Rounded background panel with a small (translated) title. Does not take mouse input. */
class OfxPanel : public juce::Component, private LanguageAware
{
public:
    OfxPanel (const juce::String& titleKey, juce::Colour accent);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }

    juce::String titleKey;
    juce::Colour accent;
};

/** Rotary knob: label above, value below. Double click = default (or the value set with
    setDoubleClickValue), Ctrl+drag = fine, right click = type the value. */
class OfxKnob : public juce::Component, private LanguageAware
{
public:
    OfxKnob (APVTS& state, const juce::String& paramId, const juce::String& labelKey, juce::Colour accent);
    void resized() override;
    void setDoubleClickValue (double value);
    double getDoubleClickValue() const { return slider.getDoubleClickReturnValue(); }

private:
    void languageChanged() override { label.setText (tr (labelKey), juce::dontSendNotification); }

    juce::String labelKey;
    juce::Label label;
    ValueSlider slider;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** Switch with text, bound to a bool parameter. */
class OfxToggle : public juce::Component, private LanguageAware
{
public:
    OfxToggle (APVTS& state, const juce::String& paramId, const juce::String& textKey, juce::Colour accent);
    void resized() override;
    juce::ToggleButton& getButton() noexcept { return button; }

private:
    void languageChanged() override { button.setButtonText (tr (textKey)); }

    juce::String textKey;
    juce::ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** Combo box bound to a choice parameter, with a small caption above it. The items shown are
    translated through the keys "choice.<English item>"; the parameter itself stays English. */
class OfxChoice : public juce::Component, private LanguageAware
{
public:
    /** labelKey may be empty for no caption. */
    OfxChoice (APVTS& state, const juce::String& paramId, const juce::String& labelKey);
    void resized() override;

private:
    void languageChanged() override;
    void refreshTexts();

    juce::String labelKey;
    juce::StringArray englishItems;
    juce::Label label;
    juce::ComboBox combo;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};
} // namespace ofx::gui
