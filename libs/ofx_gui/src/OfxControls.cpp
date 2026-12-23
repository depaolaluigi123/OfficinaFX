#include <ofx/gui/OfxControls.h>

namespace ofx::gui
{
using namespace theme;

namespace
{
    void styleCaption (juce::Label& l, const juce::String& text, float size)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::Font (size));
        l.setColour (juce::Label::textColourId, textDim);
        l.setJustificationType (juce::Justification::centred);
        l.setInterceptsMouseClicks (false, false);
    }

    juce::String translateChoice (const juce::String& englishItem)
    {
        const auto key = "choice." + englishItem;
        return core::Translations::get().contains (key) ? tr (key) : englishItem;
    }
}

// ------------------------------------------------------------------ panel
OfxPanel::OfxPanel (const juce::String& key, juce::Colour a) : titleKey (key), accent (a)
{
    setInterceptsMouseClicks (false, false);
}

void OfxPanel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    if (titleKey.isNotEmpty())
    {
        g.setColour (accent);
        g.fillRoundedRectangle (10.0f, 9.0f, 3.0f, 10.0f, 1.5f);
        g.setColour (textDim);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText (tr (titleKey).toUpperCase(), 18, 6, getWidth() - 24, 16, juce::Justification::centredLeft, false);
    }
}

// ------------------------------------------------------------------ knob
OfxKnob::OfxKnob (APVTS& state, const juce::String& paramId, const juce::String& key, juce::Colour accent)
    : labelKey (key)
{
    styleCaption (label, tr (labelKey), 11.0f);
    addAndMakeVisible (label);

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 62, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour (juce::Slider::textBoxTextColourId, text);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.4f));
    slider.setVelocityModeParameters (1.0, 1, 0.0, false, juce::ModifierKeys::ctrlModifier);
    slider.setMouseDragSensitivity (180);

    // The attachment installs its own text functions (without the unit), so ours must be set after it.
    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);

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

// Double click returns here instead of to the parameter default (e.g. pans: centre).
void OfxKnob::setDoubleClickValue (double value)
{
    slider.setDoubleClickReturnValue (true, value);
}

void OfxKnob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (14));
    slider.setBounds (r);
}

// ------------------------------------------------------------------ toggle
OfxToggle::OfxToggle (APVTS& state, const juce::String& paramId, const juce::String& key, juce::Colour accent)
    : textKey (key)
{
    button.setButtonText (tr (textKey));
    button.setColour (juce::ToggleButton::tickColourId, accent);
    addAndMakeVisible (button);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, button);
}

void OfxToggle::resized()
{
    button.setBounds (getLocalBounds());
}

// ------------------------------------------------------------------ choice
OfxChoice::OfxChoice (APVTS& state, const juce::String& paramId, const juce::String& key) : labelKey (key)
{
    styleCaption (label, tr (labelKey), 10.0f);
    label.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (label);

    if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
        englishItems = cp->choices;

    for (int i = 0; i < englishItems.size(); ++i)
        combo.addItem (translateChoice (englishItems[i]), i + 1);

    combo.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (combo);
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramId, combo);
}

void OfxChoice::refreshTexts()
{
    label.setText (tr (labelKey), juce::dontSendNotification);
    for (int i = 0; i < englishItems.size(); ++i)
        combo.changeItemText (i + 1, translateChoice (englishItems[i]));
    combo.repaint();
}

void OfxChoice::languageChanged()
{
    refreshTexts();
}

void OfxChoice::resized()
{
    auto r = getLocalBounds();
    if (labelKey.isNotEmpty())
        label.setBounds (r.removeFromTop (12));
    combo.setBounds (r);
}
} // namespace ofx::gui
