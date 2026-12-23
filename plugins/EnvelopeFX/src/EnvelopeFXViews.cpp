#include "EnvelopeFXViews.h"

#include "EnvelopeFXIds.h"

namespace ofx::envelopefx
{
void EnvView::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto a = getLocalBounds().toFloat().reduced (6.0f);
    g.setColour (panelRaised.darker (0.3f));
    g.fillRoundedRectangle (a, 4.0f);
    g.setColour (border);
    g.drawRoundedRectangle (a, 4.0f, 1.0f);
    const auto plot = a.reduced (10.0f);
    const auto px = [&] (double p) { return plot.getX() + (float) p * plot.getWidth(); };
    const auto py = [&] (double v) { return plot.getBottom() - (float) v * plot.getHeight(); }; // v in 0..1

    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) py (i / 4.0), plot.getX(), plot.getRight());

    const double vol = get (ids::volumeRange) * 0.01, lc = get (ids::lowCutRange) * 0.01,
                 hc = get (ids::highCutRange) * 0.01, gl = get (ids::glitchRange) * 0.01,
                 dr = get (ids::delayRange) * 0.01, fac = get (ids::delayTimeFactor),
                 fb = get (ids::delayFeedback) * 0.01;

    if (gl > 0.0)
    {
        g.setColour (textDim.withAlpha ((float) (0.15 + 0.35 * gl)));
        g.fillRect (juce::Rectangle<float> (px (0.125), plot.getY(), px (1.0) - px (0.125), 8.0f));
    }

    const auto curve = [&] (auto fn, juce::Colour c)
    {
        juce::Path path;
        for (int i = 0; i <= 80; ++i)
        {
            const double p = i / 80.0;
            const juce::Point<float> pt (px (p), py (juce::jlimit (0.0, 1.0, fn (1.0 - p))));
            i == 0 ? path.startNewSubPath (pt) : path.lineTo (pt);
        }
        g.setColour (c);
        g.strokePath (path, juce::PathStrokeType (2.0f));
    };
    curve ([&] (double e) { return 0.5 * (1.0 + vol * e); }, accent);                 // gain 0..2 around unity
    if (lc > 0.0)
        curve ([&] (double e) { return lc * e; }, sage);                                  // low-cut sweep (log frequency)
    if (hc > 0.0)
        curve ([&] (double e) { return 1.0 - hc * e; }, copper);                          // high-cut sweep (log frequency)

    if (dr > 0.0)
    {
        g.setColour (text.withAlpha (0.8f));
        double level = dr;
        for (int k = 1; k < 12; ++k)
        {
            const double x = fac * k;
            if (x > 1.0)
                break;
            g.drawLine (px (x), py (0.0), px (x), py (0.45 * level * (1.0 - x)), 2.0f);
            level *= fb;
        }
    }

    const float prog = proc.getEnvProgress();
    if (prog >= 0.0f)
    {
        g.setColour (text);
        g.drawLine (px (prog), plot.getY(), px (prog), plot.getBottom(), 1.5f);
    }
}
} // namespace ofx::envelopefx
