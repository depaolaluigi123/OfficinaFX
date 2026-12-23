#include <ofx/gui/GainReductionMeter.h>

namespace ofx::gui
{
using namespace theme;

GainReductionMeter::GainReductionMeter (Orientation o, juce::Colour c, const juce::String& key)
    : orientation (o), colour (c), captionKey (key)
{
    setInterceptsMouseClicks (false, false);
}

void GainReductionMeter::setRangeDb (float r)
{
    range = juce::jmax (1.0f, r);
    repaint();
}

float GainReductionMeter::fraction (float db, float rangeDb) noexcept
{
    return juce::jlimit (0.0f, 1.0f, db / juce::jmax (1.0f, rangeDb));
}

void GainReductionMeter::setReduction (float db)
{
    db = juce::jmax (0.0f, db);
    shown = db > shown ? db : juce::jmax (db, shown - 0.8f);
    if (db >= peak)
    {
        peak = db;
        holdCounter = 30;
    }
    else if (--holdCounter <= 0)
        peak = juce::jmax (db, peak - 0.5f);
    repaint();
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    if (captionKey.isNotEmpty())
    {
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.setColour (textDim);
        if (orientation == Orientation::Vertical)
            g.drawText (tr (captionKey), area.removeFromBottom (14.0f), juce::Justification::centred, false);
        else
            g.drawText (tr (captionKey), area.removeFromLeft (30.0f), juce::Justification::centredLeft, false);
    }

    g.setColour (background);
    g.fillRoundedRectangle (area, 2.0f);
    g.setColour (border);
    g.drawRoundedRectangle (area.reduced (0.5f), 2.0f, 1.0f);
    const auto inner = area.reduced (1.5f);

    const float f = fraction (shown, range), pf = fraction (peak, range);
    g.setColour (colour);
    if (orientation == Orientation::Vertical)
    {
        g.fillRect (inner.getX(), inner.getY(), inner.getWidth(), inner.getHeight() * f);
        g.setColour (text);
        g.fillRect (inner.getX(), inner.getY() + inner.getHeight() * pf - 0.5f, inner.getWidth(), 1.5f);
    }
    else
    {
        const float w = inner.getWidth() * f;
        g.fillRect (inner.getRight() - w, inner.getY(), w, inner.getHeight());
        g.setColour (text);
        g.fillRect (inner.getRight() - inner.getWidth() * pf - 0.5f, inner.getY(), 1.5f, inner.getHeight());
    }

    g.setColour (border.brighter (0.2f));
    for (int t = 1; t < 4; ++t)
    {
        const float fr = (float) t / 4.0f;
        if (orientation == Orientation::Vertical)
            g.fillRect (inner.getX(), inner.getY() + inner.getHeight() * fr, 4.0f, 1.0f);
        else
            g.fillRect (inner.getRight() - inner.getWidth() * fr, inner.getY(), 1.0f, 4.0f);
    }
}
} // namespace ofx::gui
