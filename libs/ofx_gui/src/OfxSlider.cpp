#include <ofx/gui/OfxSlider.h>

namespace ofx::gui
{
using namespace theme;

void OfxSlider::Look::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                        float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float radius = (float) getSliderThumbRadius (s);
    const float cy = (float) y + 0.5f * (float) height;
    const auto track = juce::Rectangle<float> ((float) x - radius, cy - 3.0f, (float) width + 2.0f * radius, 6.0f);
    const auto accent = s.findColour (juce::Slider::trackColourId);

    g.setColour (background);
    g.fillRoundedRectangle (track, 3.0f);
    g.setColour (border);
    g.drawRoundedRectangle (track.reduced (0.5f), 3.0f, 1.0f);

    const float px = juce::jlimit ((float) x, (float) (x + width), sliderPos);
    auto fill = track.withRight (px).reduced (1.0f, 1.0f);
    if (fill.getWidth() > 1.0f)
    {
        g.setColour (s.isEnabled() ? accent : accent.withAlpha (0.35f));
        g.fillRoundedRectangle (fill, 2.0f);
    }

    const auto thumb = juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre ({ px, cy });
    g.setColour (s.findColour (juce::Slider::thumbColourId));
    g.fillEllipse (thumb);
    g.setColour (s.isMouseOverOrDragging() ? accent : border);
    g.drawEllipse (thumb.reduced (0.5f), 1.5f);
}

OfxSlider::OfxSlider (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& key,
                      juce::Colour accent, LabelPosition position)
    : labelPosition (position), labelKey (key)
{
    label.setText (tr (labelKey), juce::dontSendNotification);
    label.setFont (juce::Font (12.0f));
    label.setColour (juce::Label::textColourId, textDim);
    label.setJustificationType (position == LabelPosition::Left ? juce::Justification::centredLeft
                                                                 : juce::Justification::bottomLeft);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    slider.setLookAndFeel (&look);
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
    slider.setColour (juce::Slider::trackColourId, accent);
    slider.setColour (juce::Slider::thumbColourId, text);
    slider.setColour (juce::Slider::textBoxTextColourId, text);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.4f));
    slider.setVelocityModeParameters (1.0, 1, 0.0, false, juce::ModifierKeys::ctrlModifier);
    slider.setMouseDragSensitivity (180);

    // The attachment installs its own text functions (without the unit), so ours must be set after it.
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);

    if (auto* p = state.getParameter (paramId))
    {
        const auto unit = p->getLabel();
        slider.textFromValueFunction = [p, unit] (double v)
        {
            auto s = p->getText (p->convertTo0to1 ((float) v), 16);
            // Texts that already end with a unit or a word ("1.2 kHz", "Off") are left as they are.
            const bool endsWithWord = s.isEmpty() || juce::CharacterFunctions::isLetter (s.getLastCharacter()) || s.endsWithChar ('%');
            return unit.isNotEmpty() && ! endsWithWord ? s + " " + unit : s;
        };
        slider.valueFromTextFunction = [p] (const juce::String& t)
        {
            return (double) p->convertFrom0to1 (p->getValueForText (t));
        };
        slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    }

    slider.updateText();
    addAndMakeVisible (slider);
}

OfxSlider::~OfxSlider()
{
    slider.setLookAndFeel (nullptr);
}

void OfxSlider::setLabelWidth (int pixels)
{
    labelWidth = juce::jmax (0, pixels);
    resized();
}

void OfxSlider::resized()
{
    auto r = getLocalBounds();
    if (labelPosition == LabelPosition::Left)
        label.setBounds (r.removeFromLeft (juce::jmin (labelWidth, r.getWidth())));
    else
        label.setBounds (r.removeFromTop (juce::jmin (16, r.getHeight())));
    slider.setBounds (r);
}
} // namespace ofx::gui
