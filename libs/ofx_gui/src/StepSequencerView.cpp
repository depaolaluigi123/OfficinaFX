#include <ofx/gui/StepSequencerView.h>

namespace ofx::gui
{
using namespace theme;

StepSequencerView::StepSequencerView (juce::Colour a) : accent (a)
{
    values.fill (0.0f);
}

void StepSequencerView::setNumSteps (int n)
{
    numSteps = juce::jlimit (1, kMaxSteps, n);
    repaint();
}

void StepSequencerView::setBipolar (bool b)
{
    bipolar = b;
    repaint();
}

void StepSequencerView::setStepValue (int step, float value, bool notify)
{
    if (step < 0 || step >= kMaxSteps)
        return;
    values[(size_t) step] = juce::jlimit (0.0f, 1.0f, value);
    repaint();
    if (notify && onStepChanged)
        onStepChanged (step, values[(size_t) step]);
}

void StepSequencerView::setCurrentStep (int step)
{
    if (step == current)
        return;
    current = step;
    repaint();
}

int StepSequencerView::stepAtX (float x, float width, int n) noexcept
{
    if (width <= 0.0f || n <= 0)
        return 0;
    return juce::jlimit (0, n - 1, (int) std::floor (x / width * (float) n));
}

float StepSequencerView::valueAtY (float y, float height) noexcept
{
    if (height <= 0.0f)
        return 0.0f;
    return juce::jlimit (0.0f, 1.0f, 1.0f - y / height);
}

void StepSequencerView::paintAt (const juce::MouseEvent& e)
{
    const auto area = getLocalBounds().toFloat().reduced (2.0f);
    const int step = stepAtX (e.position.x - area.getX(), area.getWidth(), numSteps);
    float value = valueAtY (e.position.y - area.getY(), area.getHeight());
    if (e.mods.isShiftDown()) // snap to 1/16 steps
        value = std::round (value * 16.0f) / 16.0f;
    // fill the gap if the mouse skipped steps
    const int from = lastPainted < 0 ? step : lastPainted;
    for (int s = juce::jmin (from, step); s <= juce::jmax (from, step); ++s)
        setStepValue (s, value, true);
    lastPainted = step;
}

void StepSequencerView::mouseDown (const juce::MouseEvent& e)
{
    lastPainted = -1;
    if (onGesture)
        onGesture (true);
    if (e.mods.isRightButtonDown())
    {
        const auto area = getLocalBounds().toFloat().reduced (2.0f);
        setStepValue (stepAtX (e.position.x - area.getX(), area.getWidth(), numSteps), defaultValue(), true);
        return;
    }
    paintAt (e);
}

void StepSequencerView::mouseDrag (const juce::MouseEvent& e)
{
    if (! e.mods.isRightButtonDown())
        paintAt (e);
}

void StepSequencerView::mouseUp (const juce::MouseEvent&)
{
    lastPainted = -1;
    if (onGesture)
        onGesture (false);
}

void StepSequencerView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto area = getLocalBounds().toFloat().reduced (2.0f);
    setStepValue (stepAtX (e.position.x - area.getX(), area.getWidth(), numSteps), defaultValue(), true);
}

void StepSequencerView::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    const auto area = getLocalBounds().toFloat().reduced (2.0f);
    const float w = area.getWidth() / (float) numSteps;

    for (int i = 0; i < numSteps; ++i)
    {
        const float x = area.getX() + (float) i * w;
        if (i == current)
        {
            g.setColour (accent.withAlpha (0.16f));
            g.fillRect (x, area.getY(), w, area.getHeight());
        }
        if (i % 4 == 0 && i > 0)
        {
            g.setColour (border);
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
        }

        const float v = values[(size_t) i];
        const auto cell = juce::Rectangle<float> (x + 1.5f, area.getY() + 2.0f, w - 3.0f, area.getHeight() - 4.0f);
        g.setColour (background);
        g.fillRoundedRectangle (cell, 2.0f);
        g.setColour (i == current ? accent.brighter (0.3f) : accent);
        if (bipolar)
        {
            const float mid = cell.getCentreY();
            const float y = cell.getBottom() - v * cell.getHeight();
            g.fillRect (cell.getX(), juce::jmin (mid, y), cell.getWidth(), std::abs (mid - y));
            g.setColour (border);
            g.drawHorizontalLine ((int) mid, cell.getX(), cell.getRight());
        }
        else
            g.fillRect (cell.getX(), cell.getBottom() - v * cell.getHeight(), cell.getWidth(), v * cell.getHeight());
    }
    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 5.0f, 1.0f);
}
} // namespace ofx::gui
