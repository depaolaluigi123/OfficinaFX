#include <ofx/gui/SpectrumView.h>

namespace ofx::gui
{
using namespace theme;

SpectrumView::SpectrumView (juce::Colour a) : accent (a)
{
    setInterceptsMouseClicks (false, false);
}

void SpectrumView::setDbRange (float minDb, float maxDb)
{
    dbScale = { (double) minDb, (double) maxDb };
    repaint();
}

void SpectrumView::setFrequencyRange (double minHz, double maxHz)
{
    freqScale = { minHz, maxHz };
    repaint();
}

void SpectrumView::setSpectrum (Layer layer, const float* db, int numBins, double sampleRate)
{
    auto& d = layers[layer];
    d.db.assign (db, db + juce::jmax (0, numBins));
    d.sampleRate = sampleRate;
    repaint();
}

void SpectrumView::clearLayer (Layer layer)
{
    layers[layer].db.clear();
    repaint();
}

juce::Rectangle<float> SpectrumView::getPlotArea() const
{
    return getLocalBounds().toFloat().reduced (2.0f).withTrimmedLeft (28.0f).withTrimmedBottom (14.0f);
}

float SpectrumView::frequencyToX (double hz) const
{
    const auto r = getPlotArea();
    return r.getX() + freqScale.toNorm (hz) * r.getWidth();
}

double SpectrumView::xToFrequency (float x) const
{
    const auto r = getPlotArea();
    return freqScale.fromNorm ((x - r.getX()) / juce::jmax (1.0f, r.getWidth()));
}

float SpectrumView::dbToY (float db) const
{
    const auto r = getPlotArea();
    return r.getBottom() - dbScale.toNorm (db) * r.getHeight();
}

float SpectrumView::yToDb (float y) const
{
    const auto r = getPlotArea();
    return (float) dbScale.fromNorm ((r.getBottom() - y) / juce::jmax (1.0f, r.getHeight()));
}

juce::Path SpectrumView::buildPath (Layer layer, bool closeToBottom) const
{
    juce::Path p;
    const auto& d = layers[layer];
    const auto r = getPlotArea();
    const int numBins = (int) d.db.size();
    if (numBins < 2 || r.getWidth() < 2.0f)
        return p;

    const double binHz = d.sampleRate * 0.5 / (numBins - 1);
    const int columns = (int) r.getWidth();
    bool started = false;
    float lastX = r.getX();
    for (int c = 0; c < columns; ++c)
    {
        const double f0 = freqScale.fromNorm ((float) c / (float) columns);
        const double f1 = freqScale.fromNorm ((float) (c + 1) / (float) columns);
        const int b0 = juce::jlimit (0, numBins - 1, (int) std::floor (f0 / binHz));
        const int b1 = juce::jlimit (b0, numBins - 1, (int) std::ceil (f1 / binHz));
        float v = -1000.0f;
        for (int b = b0; b <= b1; ++b)
            v = juce::jmax (v, d.db[(size_t) b]);
        const float y = juce::jlimit (r.getY(), r.getBottom(), dbToY (v));
        lastX = r.getX() + (float) c;
        if (! started)
        {
            if (closeToBottom)
            {
                p.startNewSubPath (lastX, r.getBottom());
                p.lineTo (lastX, y);
            }
            else
                p.startNewSubPath (lastX, y);
            started = true;
        }
        else
            p.lineTo (lastX, y);
    }
    if (started && closeToBottom)
    {
        p.lineTo (lastX, r.getBottom());
        p.closeSubPath();
    }
    return p;
}

void SpectrumView::paint (juce::Graphics& g)
{
    const auto r = getPlotArea();
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);

    // grid
    g.setFont (juce::Font (9.0f));
    const double freqLines[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (double f : freqLines)
    {
        if (f < freqScale.lo || f > freqScale.hi)
            continue;
        const float x = frequencyToX (f);
        g.setColour (border.withAlpha (0.7f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        const juce::String label = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);
        g.drawText (label, (int) x - 14, (int) r.getBottom() + 1, 28, 12, juce::Justification::centred, false);
    }
    const double span = dbScale.hi - dbScale.lo;
    const double step = span > 60.0 ? 12.0 : span > 30.0 ? 6.0 : 3.0;
    for (double db = std::ceil (dbScale.lo / step) * step; db <= dbScale.hi; db += step)
    {
        const float y = dbToY ((float) db);
        g.setColour (border.withAlpha (db == 0.0 ? 1.0f : 0.6f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String ((int) db), 0, (int) y - 6, 26, 12, juce::Justification::centredRight, false);
    }

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    if (! layers[Pre].db.empty())
    {
        g.setColour (textDim.withAlpha (0.25f));
        g.fillPath (buildPath (Pre, true));
    }
    if (! layers[Post].db.empty())
    {
        g.setColour (accent.withAlpha (0.28f));
        g.fillPath (buildPath (Post, true));
        g.setColour (accent);
        g.strokePath (buildPath (Post, false), juce::PathStrokeType (1.4f));
    }
    if (! layers[PeakHold].db.empty())
    {
        g.setColour (text.withAlpha (0.6f));
        g.strokePath (buildPath (PeakHold, false), juce::PathStrokeType (1.0f));
    }
    g.restoreState();

    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
}
} // namespace ofx::gui
