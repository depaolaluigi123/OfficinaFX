#include <ofx/gui/XYPad.h>

namespace ofx::gui
{
using namespace theme;

XYPad::XYPad (juce::Colour a) : accent (a) {}

void XYPad::setAxisKeys (const juce::String& xk, const juce::String& yk)
{
    xKey = xk;
    yKey = yk;
    repaint();
}

juce::Rectangle<float> XYPad::getPadArea() const
{
    return getLocalBounds().toFloat().reduced (3.0f);
}

juce::Point<float> XYPad::valuesFromPosition (juce::Point<float> p, juce::Rectangle<float> area) noexcept
{
    return { juce::jlimit (0.0f, 1.0f, (p.x - area.getX()) / juce::jmax (1.0f, area.getWidth())),
             juce::jlimit (0.0f, 1.0f, 1.0f - (p.y - area.getY()) / juce::jmax (1.0f, area.getHeight())) };
}

juce::Point<float> XYPad::getKnobPosition() const
{
    const auto a = getPadArea();
    return { a.getX() + xValue * a.getWidth(), a.getBottom() - yValue * a.getHeight() };
}

void XYPad::setValues (float x, float y, bool notify)
{
    xValue = juce::jlimit (0.0f, 1.0f, x);
    yValue = juce::jlimit (0.0f, 1.0f, y);
    repaint();
    if (notify)
    {
        if (onChange)
            onChange (xValue, yValue);
    }
}

void XYPad::attach (APVTS& state, const juce::String& xParamId, const juce::String& yParamId)
{
    auto* px = state.getParameter (xParamId);
    auto* py = state.getParameter (yParamId);
    xParam = px;
    yParam = py;
    jassert (px != nullptr && py != nullptr);
    if (px == nullptr || py == nullptr)
        return;

    xAttachment = std::make_unique<juce::ParameterAttachment> (*px, [this, px] (float real)
    {
        xValue = px->convertTo0to1 (real);
        repaint();
    });
    yAttachment = std::make_unique<juce::ParameterAttachment> (*py, [this, py] (float real)
    {
        yValue = py->convertTo0to1 (real);
        repaint();
    });
    xAttachment->sendInitialUpdate();
    yAttachment->sendInitialUpdate();
    defaultX = px->getDefaultValue();
    defaultY = py->getDefaultValue();
}

void XYPad::applyFromMouse (const juce::MouseEvent& e)
{
    const auto area = getPadArea();
    juce::Point<float> v;
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        // fine mode: movement is scaled down relative to where the drag started
        const auto delta = e.position - e.mouseDownPosition.toFloat();
        v = { dragStartValues.x + 0.1f * delta.x / juce::jmax (1.0f, area.getWidth()),
              dragStartValues.y - 0.1f * delta.y / juce::jmax (1.0f, area.getHeight()) };
        v = { juce::jlimit (0.0f, 1.0f, v.x), juce::jlimit (0.0f, 1.0f, v.y) };
    }
    else
        v = valuesFromPosition (e.position, area);

    xValue = v.x;
    yValue = v.y;
    if (xAttachment != nullptr && yAttachment != nullptr)
    {
        xAttachment->setValueAsPartOfGesture (xParam->convertFrom0to1 (xValue));
        yAttachment->setValueAsPartOfGesture (yParam->convertFrom0to1 (yValue));
    }
    if (onChange)
        onChange (xValue, yValue);
    repaint();
}

void XYPad::mouseDown (const juce::MouseEvent& e)
{
    dragStartValues = { xValue, yValue };
    inGesture = true;
    if (xAttachment != nullptr)
        xAttachment->beginGesture();
    if (yAttachment != nullptr)
        yAttachment->beginGesture();
    if (onGesture)
        onGesture (true);
    if (! (e.mods.isCommandDown() || e.mods.isCtrlDown()))
        applyFromMouse (e);
}

void XYPad::mouseDrag (const juce::MouseEvent& e)
{
    applyFromMouse (e);
}

void XYPad::mouseUp (const juce::MouseEvent&)
{
    if (! inGesture)
        return;
    inGesture = false;
    if (xAttachment != nullptr)
        xAttachment->endGesture();
    if (yAttachment != nullptr)
        yAttachment->endGesture();
    if (onGesture)
        onGesture (false);
}

void XYPad::mouseDoubleClick (const juce::MouseEvent&)
{
    xValue = defaultX;
    yValue = defaultY;
    if (xAttachment != nullptr && yAttachment != nullptr)
    {
        xAttachment->setValueAsCompleteGesture (xParam->convertFrom0to1 (xValue));
        yAttachment->setValueAsCompleteGesture (yParam->convertFrom0to1 (yValue));
    }
    if (onChange)
        onChange (xValue, yValue);
    repaint();
}

void XYPad::paint (juce::Graphics& g)
{
    const auto area = getPadArea();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (area, 5.0f, 1.0f);

    // grid: quarters, with a brighter centre
    for (int i = 1; i < 4; ++i)
    {
        g.setColour (border.withAlpha (i == 2 ? 1.0f : 0.5f));
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) i / 4.0f), area.getY(), area.getBottom());
        g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) i / 4.0f), area.getX(), area.getRight());
    }

    const auto p = getKnobPosition();
    g.setColour (accent.withAlpha (0.35f));
    g.drawVerticalLine ((int) p.x, area.getY(), area.getBottom());
    g.drawHorizontalLine ((int) p.y, area.getX(), area.getRight());
    g.setColour (accent);
    g.fillEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f);
    g.setColour (text);
    g.drawEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f, 1.5f);

    g.setFont (juce::Font (10.0f));
    g.setColour (textDim);
    if (xKey.isNotEmpty())
        g.drawText (tr (xKey), getLocalBounds().removeFromBottom (14).reduced (6, 0), juce::Justification::centredRight, false);
    if (yKey.isNotEmpty())
        g.drawText (tr (yKey), getLocalBounds().removeFromTop (14).reduced (6, 0), juce::Justification::centredLeft, false);
}
} // namespace ofx::gui
