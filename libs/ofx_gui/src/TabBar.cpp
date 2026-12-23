#include <ofx/gui/TabBar.h>

namespace ofx::gui
{
using namespace theme;

TabBar::TabBar (std::vector<juce::String> labelKeys, juce::Colour a) : keys (std::move (labelKeys)), accent (a) {}

void TabBar::setSelected (int index, bool notify)
{
    index = juce::jlimit (0, juce::jmax (0, getNumTabs() - 1), index);
    if (index == selected)
        return;
    selected = index;
    repaint();
    if (notify && onChange)
        onChange (selected);
}

int TabBar::tabAtX (float x, float total, int n) noexcept
{
    if (n <= 0 || total <= 0.0f || x < 0.0f || x >= total)
        return -1;
    return juce::jmin (n - 1, (int) (x / total * (float) n));
}

void TabBar::mouseDown (const juce::MouseEvent& e)
{
    const int hit = tabAtX (e.position.x, (float) getWidth(), getNumTabs());
    if (hit >= 0)
        setSelected (hit, true);
}

void TabBar::paint (juce::Graphics& g)
{
    const int n = getNumTabs();
    if (n == 0)
        return;
    const float w = (float) getWidth() / (float) n;
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    for (int i = 0; i < n; ++i)
    {
        const auto r = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (1.0f, 0.0f);
        const bool on = i == selected;
        g.setColour (on ? panelRaised : panel);
        g.fillRoundedRectangle (r.withTrimmedBottom (2.0f), 4.0f);
        if (on)
        {
            g.setColour (accent);
            g.fillRect (r.getX() + 6.0f, r.getBottom() - 3.0f, r.getWidth() - 12.0f, 2.0f);
        }
        g.setColour (on ? text : textDim);
        g.drawText (tr (keys[(size_t) i]), r.withTrimmedBottom (3.0f), juce::Justification::centred, false);
    }
}
} // namespace ofx::gui
