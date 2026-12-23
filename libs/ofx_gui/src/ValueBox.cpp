#include <ofx/gui/ValueBox.h>

namespace ofx::gui
{
ValueBox::ValueBox (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, Look l)
    : param (state.getParameter (paramId)), look (l)
{
    jassert (param != nullptr);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setRepaintsOnMouseActivity (true);
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { value = v; repaint(); });
    attachment->sendInitialUpdate();
}

juce::String ValueBox::shownText() const
{
    const float v = shownValue();
    return format ? format (v) : param->getText (param->convertTo0to1 (v), 16);
}

void ValueBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (look.fill);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (isMouseOverOrDragging() ? look.accent : look.outline);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (look.text);
    g.setFont (juce::Font (look.fontSize));
    g.drawText (shownText(), getLocalBounds(), juce::Justification::centred, false);
}

void ValueBox::openEntry()
{
    entry.open (*this, getLocalBounds(), shownText(), look.accent, [this] (const juce::String& t) { applyText (t); });
}

void ValueBox::applyText (const juce::String& typed)
{
    const auto t = ValueEntry::clean (typed);
    const float n = juce::jlimit (0.0f, 1.0f, param->getValueForText (t));
    if (t == shownText() || ! ValueEntry::isMeaningful (t, param->getText (n, 16)))
        return;
    attachment->setValueAsCompleteGesture (param->convertFrom0to1 (n));
}

void ValueBox::mouseDown (const juce::MouseEvent& e)
{
    rightPress = e.mods.isRightButtonDown();
    if (rightPress)
    {
        openEntry();
        return;
    }
    dragging = false;
    dragNorm = param->convertTo0to1 (shownValue());
    lastY = e.position.y;
}

void ValueBox::mouseDrag (const juce::MouseEvent& e)
{
    if (rightPress)
        return;
    if (! dragging)
    {
        if (e.getDistanceFromDragStart() < 2)
            return;
        dragging = true;
        attachment->beginGesture();
    }
    const float pixels = e.mods.isCtrlDown() || e.mods.isShiftDown() ? 2000.0f : 250.0f;
    dragNorm = juce::jlimit (lowestDrag, 1.0f, dragNorm + (lastY - e.position.y) / pixels);
    lastY = e.position.y;
    attachment->setValueAsPartOfGesture (param->convertFrom0to1 (dragNorm));
}

void ValueBox::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        attachment->endGesture();
    dragging = false;
}

void ValueBox::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! rightPress)
        attachment->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
}

void ValueBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (w.deltaY == 0.0f)
        return;
    const float n = param->convertTo0to1 (shownValue()) + (w.deltaY > 0.0f ? 0.01f : -0.01f);
    attachment->setValueAsCompleteGesture (param->convertFrom0to1 (juce::jlimit (lowestDrag, 1.0f, n)));
}
} // namespace ofx::gui
