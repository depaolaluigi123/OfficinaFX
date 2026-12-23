#include <ofx/gui/StereoMeters.h>

namespace ofx::gui
{
using namespace theme;

// ------------------------------------------------------------------ goniometer
Goniometer::Goniometer (juce::Colour a) : accent (a), fifoL ((size_t) kFifo, 0.0f), fifoR ((size_t) kFifo, 0.0f)
{
    setInterceptsMouseClicks (false, false);
}

void Goniometer::pushSamples (const float* left, const float* right, int n) noexcept
{
    int w = writeIndex.load (std::memory_order_relaxed);
    const int r = readIndex.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
    {
        const int next = (w + 1) % kFifo;
        if (next == r)
            break; // full: drop
        fifoL[(size_t) w] = left[i];
        fifoR[(size_t) w] = right[i];
        w = next;
    }
    writeIndex.store (w, std::memory_order_release);
}

void Goniometer::refresh()
{
    const int w = writeIndex.load (std::memory_order_acquire);
    int r = readIndex.load (std::memory_order_relaxed);
    while (r != w)
    {
        history.push_back ({ fifoL[(size_t) r], fifoR[(size_t) r] });
        r = (r + 1) % kFifo;
    }
    readIndex.store (r, std::memory_order_release);
    if ((int) history.size() > kHistory)
        history.erase (history.begin(), history.end() - kHistory);
    repaint();
}

void Goniometer::clear()
{
    history.clear();
    readIndex.store (writeIndex.load());
    repaint();
}

juce::Point<float> Goniometer::sampleToPoint (float l, float r, juce::Rectangle<float> area) noexcept
{
    const float half = 0.5f * juce::jmin (area.getWidth(), area.getHeight());
    const float side = (r - l) * 0.70710678f, mid = (l + r) * 0.70710678f;
    const float x = juce::jlimit (-1.0f, 1.0f, side), y = juce::jlimit (-1.0f, 1.0f, mid);
    return { area.getCentreX() + x * half, area.getCentreY() - y * half };
}

void Goniometer::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    const auto area = getLocalBounds().toFloat().reduced (8.0f);
    const float half = 0.5f * juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();

    g.setColour (border);
    g.drawEllipse (c.x - half, c.y - half, 2 * half, 2 * half, 1.0f);
    g.drawLine (c.x - half, c.y, c.x + half, c.y);
    g.drawLine (c.x, c.y - half, c.x, c.y + half);
    const float d = half * 0.7071f;
    g.setColour (border.withAlpha (0.6f));
    g.drawLine (c.x - d, c.y + d, c.x + d, c.y - d);
    g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d);

    g.setFont (juce::Font (9.0f, juce::Font::bold));
    g.setColour (textDim);
    g.drawText ("L", (int) (c.x - d) - 12, (int) (c.y - d) - 6, 12, 12, juce::Justification::centred, false);
    g.drawText ("R", (int) (c.x + d), (int) (c.y - d) - 6, 12, 12, juce::Justification::centred, false);
    g.drawText ("M", (int) c.x - 6, (int) (c.y - half) - 2, 12, 12, juce::Justification::centred, false);
    g.drawText ("S", (int) (c.x + half) - 10, (int) c.y - 6, 12, 12, juce::Justification::centred, false);

    const int n = (int) history.size();
    for (int i = 0; i < n; ++i)
    {
        const auto p = sampleToPoint (history[(size_t) i].x, history[(size_t) i].y, area);
        const float age = (float) (i + 1) / (float) n; // 0 = oldest, 1 = newest
        g.setColour (accent.withAlpha (0.05f + 0.55f * age * age));
        g.fillRect (p.x - 0.75f, p.y - 0.75f, 1.5f, 1.5f);
    }
}

// ------------------------------------------------------------------ correlation
void CorrelationMeter::setValue (float c)
{
    c = juce::jlimit (-1.0f, 1.0f, c);
    shown += 0.35f * (c - shown);
    repaint();
}

void CorrelationMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.setColour (textDim);
    g.drawText (tr ("gui.corr"), r.removeFromTop (13.0f), juce::Justification::centredLeft, false);

    auto bar = r.removeFromTop (12.0f);
    g.setColour (background);
    g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (border);
    g.drawRoundedRectangle (bar.reduced (0.5f), 3.0f, 1.0f);

    const float mid = bar.getCentreX();
    const float x = mid + shown * 0.5f * (bar.getWidth() - 2.0f);
    g.setColour (shown >= 0.0f ? meterLow : meterHigh);
    g.fillRect (juce::jmin (mid, x), bar.getY() + 2.0f, std::abs (x - mid), bar.getHeight() - 4.0f);
    g.setColour (text);
    g.fillRect (mid - 0.5f, bar.getY(), 1.0f, bar.getHeight());

    g.setFont (juce::Font (9.0f));
    g.setColour (textDim);
    g.drawText ("-1", r.withWidth (30.0f), juce::Justification::centredLeft, false);
    g.drawText ("0", r.withSizeKeepingCentre (30.0f, r.getHeight()), juce::Justification::centred, false);
    g.drawText ("+1", r.removeFromRight (30.0f), juce::Justification::centredRight, false);
}
} // namespace ofx::gui
