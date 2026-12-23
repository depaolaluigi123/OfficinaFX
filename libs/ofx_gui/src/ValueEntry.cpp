#include <ofx/gui/Theme.h>
#include <ofx/gui/ValueEntry.h>

namespace ofx::gui
{
ValueEntry::~ValueEntry()
{
    juce::Desktop::getInstance().removeGlobalMouseListener (this);
}

void ValueEntry::open (juce::Component& target, juce::Rectangle<int> area, const juce::String& text,
                       juce::Colour accent, std::function<void (const juce::String&)> onConfirm)
{
    close();
    if (editor == nullptr)
    {
        editor = std::make_unique<juce::TextEditor>();
        editor->setJustification (juce::Justification::centred);
        editor->setFont (juce::Font (12.0f));
        editor->setBorder ({ 1, 2, 1, 2 });
        editor->setIndents (0, 0);
        editor->setSelectAllWhenFocused (true);
        editor->setPopupMenuEnabled (false);
        editor->setColour (juce::TextEditor::backgroundColourId, theme::background);
        editor->setColour (juce::TextEditor::textColourId, theme::text);
        editor->onReturnKey = [this] { confirm(); };
        editor->onEscapeKey = [this] { close(); };
        editor->onFocusLost = [this] { close(); };
    }
    for (auto id : { juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId })
        editor->setColour (id, accent);
    editor->setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.4f));

    // The parent leaves more room than a narrow control.
    auto* parent = target.getParentComponent() != nullptr ? target.getParentComponent() : &target;
    const auto centre = parent->getLocalPoint (&target, area.getCentre());
    const auto room = parent->getLocalBounds();
    parent->addAndMakeVisible (*editor);
    editor->setBounds (juce::Rectangle<int> (juce::jmin (room.getWidth(), juce::jmax (56, area.getWidth())), 20)
                           .withCentre (centre)
                           .constrainedWithin (room));
    editor->setText (text, false);
    editor->toFront (false);
    callback = std::move (onConfirm);
    opened = true;
    juce::Desktop::getInstance().addGlobalMouseListener (this);
    if (editor->isShowing())
        editor->grabKeyboardFocus();
    editor->selectAll();
}

void ValueEntry::close()
{
    if (! opened)
        return;
    opened = false; // first: hiding the field also reports a lost focus
    juce::Desktop::getInstance().removeGlobalMouseListener (this);
    callback = nullptr;
    editor->setVisible (false);
}

void ValueEntry::confirm()
{
    if (! opened)
        return;
    const auto typed = editor->getText();
    const auto action = std::move (callback);
    close();
    if (action)
        action (typed);
}

void ValueEntry::mouseDown (const juce::MouseEvent& e)
{
    // The press that opened the field is reported here too: it happened before the field was shown.
    if (opened && e.eventComponent != editor.get() && ! editor->isParentOf (e.eventComponent)
        && ! e.mods.isRightButtonDown())
        close();
}

juce::String ValueEntry::clean (const juce::String& typed)
{
    const auto t = typed.trim();
    return t.containsChar ('.') ? t : t.replaceCharacter (',', '.');
}

bool ValueEntry::isMeaningful (const juce::String& typed, const juce::String& shownForValue)
{
    return typed.containsAnyOf ("0123456789") || (typed.isNotEmpty() && typed.equalsIgnoreCase (shownForValue));
}

// ------------------------------------------------------------------ slider
void ValueSlider::openEntry()
{
    const int boxHeight = getTextBoxPosition() == TextBoxBelow ? getTextBoxHeight() : 0;
    auto area = boxHeight > 0 ? getLocalBounds().removeFromBottom (boxHeight) : getLocalBounds();
    // A text box at the side (horizontal sliders): the field goes over the box, not over the whole track.
    if (getTextBoxPosition() == TextBoxRight || getTextBoxPosition() == TextBoxLeft)
    {
        const auto box = getLookAndFeel().getSliderLayout (*this).textBoxBounds;
        if (! box.isEmpty())
            area = box;
    }
    entry.open (*this, area, getTextFromValue (getValue()),
                findColour (isRotary() ? rotarySliderFillColourId : trackColourId).withAlpha (1.0f),
                [this] (const juce::String& t) { applyText (t); });
}

void ValueSlider::applyText (const juce::String& typed)
{
    const auto t = ValueEntry::clean (typed);
    const double v = getValueFromText (t);
    if (t == getTextFromValue (getValue()) || ! ValueEntry::isMeaningful (t, getTextFromValue (v)))
        return;
    ScopedDragNotification gesture (*this);
    setValue (v, juce::sendNotificationSync);
}

void ValueSlider::mouseDown (const juce::MouseEvent& e)
{
    rightPress = e.mods.isRightButtonDown();
    if (! rightPress)
        Slider::mouseDown (e);
    else if (isEnabled())
        openEntry();
}

void ValueSlider::mouseDrag (const juce::MouseEvent& e)
{
    if (! rightPress)
        Slider::mouseDrag (e);
}

void ValueSlider::mouseUp (const juce::MouseEvent& e)
{
    if (! rightPress)
        Slider::mouseUp (e);
}

void ValueSlider::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! rightPress)
        Slider::mouseDoubleClick (e);
}
} // namespace ofx::gui
