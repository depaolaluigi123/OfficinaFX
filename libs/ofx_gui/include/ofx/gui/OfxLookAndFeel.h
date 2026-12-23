// OfficinaFX - flat vector look and feel. GPLv3.
#pragma once

#include <ofx/gui/Theme.h>

namespace ofx::gui
{
class OfxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OfxLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool highlighted, bool down) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (12.0f); }
    juce::Font getPopupMenuFont() override { return juce::Font (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (12.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
};
} // namespace ofx::gui
