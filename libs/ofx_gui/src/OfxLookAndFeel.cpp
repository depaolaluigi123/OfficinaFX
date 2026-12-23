#include <ofx/gui/OfxLookAndFeel.h>

namespace ofx::gui
{
using namespace theme;

OfxLookAndFeel::OfxLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);

    setColour (juce::Slider::rotarySliderFillColourId, copper);
    setColour (juce::Slider::rotarySliderOutlineColourId, border);
    setColour (juce::Slider::thumbColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, copper.withAlpha (0.4f));

    setColour (juce::ComboBox::backgroundColourId, panelRaised);
    setColour (juce::ComboBox::outlineColourId, border);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, textDim);

    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, copper.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);

    setColour (juce::TextButton::buttonColourId, panelRaised);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, text);

    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, copper);

    setColour (juce::TextEditor::backgroundColourId, background);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, border);
    setColour (juce::TextEditor::focusedOutlineColourId, copper);
    setColour (juce::CaretComponent::caretColourId, text);

    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, border);
}

void OfxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                       float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (3.0f);
    const float outer = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const float arcRadius = outer - 1.5f;
    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const bool enabled = slider.isEnabled();

    // body
    const float bodyRadius = outer - 6.0f;
    g.setColour (panelRaised);
    g.fillEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setColour (border);
    g.drawEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f, 1.0f);

    // track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (border);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc (from the default position for bipolar-looking parameters it would start in the
    // middle; here every arc starts at the minimum)
    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (enabled ? accent : accent.withAlpha (0.3f));
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // white notch
    juce::Path notch;
    const float r0 = bodyRadius * 0.35f, r1 = bodyRadius * 0.9f;
    notch.startNewSubPath (centre.x + r0 * std::sin (angle), centre.y - r0 * std::cos (angle));
    notch.lineTo (centre.x + r1 * std::sin (angle), centre.y - r1 * std::cos (angle));
    g.setColour (text);
    g.strokePath (notch, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void OfxLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const float h = juce::jmin (area.getHeight(), 16.0f);
    const float w = h * 1.8f;
    const auto pill = juce::Rectangle<float> (area.getX(), area.getCentreY() - h * 0.5f, w, h);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);

    g.setColour (on ? accent.withAlpha (0.28f) : panelRaised);
    g.fillRoundedRectangle (pill, h * 0.5f);
    g.setColour (on ? accent : border);
    g.drawRoundedRectangle (pill, h * 0.5f, 1.0f);

    const float knob = h - 6.0f;
    const float kx = on ? pill.getRight() - knob - 3.0f : pill.getX() + 3.0f;
    g.setColour (on ? accent : textDim);
    g.fillEllipse (kx, pill.getCentreY() - knob * 0.5f, knob, knob);

    g.setColour (highlighted ? text : (on ? text : textDim));
    g.setFont (juce::Font (12.0f));
    g.drawText (b.getButtonText(), juce::Rectangle<float> (pill.getRight() + 5.0f, area.getY(),
                                                           area.getRight() - pill.getRight() - 5.0f, area.getHeight()),
                juce::Justification::centredLeft, true);
}

void OfxLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int,
                                   juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) width - 10.0f, cy = (float) height * 0.5f;
    arrow.addTriangle (cx - 3.5f, cy - 2.0f, cx + 3.5f, cy - 2.0f, cx, cy + 2.5f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void OfxLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour,
                                           bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = colour;
    if (down)
        fill = fill.brighter (0.15f);
    else if (highlighted)
        fill = fill.brighter (0.08f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}
} // namespace ofx::gui
