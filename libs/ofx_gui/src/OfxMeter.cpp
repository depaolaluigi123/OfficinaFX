#include <ofx/gui/OfxMeter.h>

namespace ofx::gui
{
using namespace theme;

OfxMeter::OfxMeter (Kind k, int numChannels, const juce::String& cap, juce::Colour redColour)
    : kind (k), captionKey (cap), reductionColour (redColour), channels ((size_t) numChannels)
{
    setInterceptsMouseClicks (false, false);
    rangeDb = kind == Kind::Level ? 60.0f : 24.0f;
    for (auto& c : channels)
        c.value = c.peak = kind == Kind::Level ? -100.0f : 0.0f;
}

void OfxMeter::setValue (int index, float db)
{
    auto& c = channels[(size_t) index];

    if (kind == Kind::Level)
    {
        c.value = db > c.value ? db : juce::jmax (db, c.value - 1.2f);
        if (db >= c.peak)
        {
            c.peak = db;
            c.holdCounter = 45;
        }
        else if (--c.holdCounter <= 0)
            c.peak = juce::jmax (db, c.peak - 1.0f);
    }
    else
    {
        db = juce::jmax (0.0f, db);
        c.value = db > c.value ? db : juce::jmax (db, c.value - 0.8f);
    }

    repaint();
}

float OfxMeter::toFraction (float db) const
{
    if (kind == Kind::Level)
        return juce::jlimit (0.0f, 1.0f, (db + rangeDb) / rangeDb);
    return juce::jlimit (0.0f, 1.0f, db / rangeDb);
}

void OfxMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto captionArea = area.removeFromBottom (14.0f);
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (tr (captionKey), captionArea, juce::Justification::centred, false);

    area.removeFromBottom (2.0f);
    const int n = (int) channels.size();
    const float gap = 4.0f;
    const float barW = (area.getWidth() - gap * (float) (n - 1)) / (float) juce::jmax (1, n);

    for (int i = 0; i < n; ++i)
    {
        const auto bar = juce::Rectangle<float> (area.getX() + (float) i * (barW + gap), area.getY(), barW, area.getHeight());
        g.setColour (background);
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (border);
        g.drawRoundedRectangle (bar.reduced (0.5f), 2.0f, 1.0f);

        const auto inner = bar.reduced (1.5f);
        const auto& c = channels[(size_t) i];
        const float fraction = toFraction (c.value);

        if (kind == Kind::Level)
        {
            const float h = inner.getHeight() * fraction;
            const auto fill = juce::Rectangle<float> (inner.getX(), inner.getBottom() - h, inner.getWidth(), h);
            juce::ColourGradient grad (meterHigh, inner.getX(), inner.getY(), meterLow, inner.getX(), inner.getBottom(), false);
            grad.addColour (0.12, meterMid);
            grad.addColour (0.4, meterLow);
            g.setGradientFill (grad);
            g.fillRect (fill);

            const float py = inner.getBottom() - inner.getHeight() * toFraction (c.peak);
            g.setColour (text);
            g.fillRect (inner.getX(), py - 0.5f, inner.getWidth(), 1.5f);
        }
        else
        {
            const float h = inner.getHeight() * fraction;
            g.setColour (reductionColour);
            g.fillRect (inner.getX(), inner.getY(), inner.getWidth(), h);
        }

        // scale ticks
        g.setColour (border.brighter (0.2f));
        const int numTicks = kind == Kind::Level ? 5 : 4; // every 12 dB (level) / 6 dB (reduction)
        for (int t = 1; t <= numTicks; ++t)
        {
            const float f = (float) t / (float) (numTicks + 1);
            const float ty = inner.getY() + inner.getHeight() * f;
            g.fillRect (inner.getX(), ty, 4.0f, 1.0f);
            g.fillRect (inner.getRight() - 4.0f, ty, 4.0f, 1.0f);
        }
    }
}
} // namespace ofx::gui

