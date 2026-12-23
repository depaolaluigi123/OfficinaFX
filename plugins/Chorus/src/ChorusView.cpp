#include "ChorusView.h"

#include "ChorusIds.h"

#include <ofx/dsp/Math.h>
#include <ofx/gui/Theme.h>

namespace ofx::chorus
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff7fa8d9 };
    constexpr double kHalfSpanMs = 6.5;
}

ChorusView::ChorusView (ChorusProcessor& p) : proc (p), accent (kAccent)
{
    setInterceptsMouseClicks (false, false);
}

Params ChorusView::readParams() const
{
    auto& s = proc.getState();
    auto get = [&s] (const char* id) { return (double) s.getRawParameterValue (id)->load(); };
    Params p;
    p.mode = (int) std::lround (get (ids::mode));
    p.voices = (int) std::lround (get (ids::voices));
    p.rate = get (ids::rate);
    p.depth = get (ids::depth) * 0.01;
    p.delayMs = get (ids::delay);
    p.width = get (ids::width) * 0.01;
    return p;
}

double ChorusView::tapDelayMs (const Params& p, int k, int c, double x) noexcept
{
    const double amp = modulationMs (p.depth, p.delayMs, p.rate);
    double m;
    if (p.mode == 1)
    {
        const double rot = c == 1 ? kEnsembleRotation * p.width : 0.0;
        const double fastCycles = std::min (kEnsembleFastRatio * p.rate, kEnsembleFastMaxHz) / std::max (1.0e-3, p.rate);
        m = (std::sin (dsp::kTwoPi * (x + (double) k / kEnsembleTaps + rot))
             + kEnsembleFastWeight * std::sin (dsp::kTwoPi * (fastCycles * x + (double) k / kEnsembleTaps + rot)))
            / (1.0 + kEnsembleFastWeight);
    }
    else
    {
        const int n = std::clamp (p.voices, 1, kMaxVoices);
        const double off = c == 1 ? kRightPhaseOffset * p.width : 0.0;
        m = std::sin (dsp::kTwoPi * (x + (double) k / n + off));
    }
    return p.delayMs + amp * m;
}

void ChorusView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (b, 5.0f);
    const auto r = b.reduced (10.0f, 8.0f);

    const Params p = readParams();
    const int nv = p.mode == 1 ? kEnsembleTaps : std::clamp (p.voices, 1, kMaxVoices);
    const double centre = p.delayMs;
    auto yFor = [&] (double ms)
    {
        const double t = std::clamp ((ms - (centre - kHalfSpanMs)) / (2.0 * kHalfSpanMs), 0.0, 1.0);
        return r.getBottom() - (float) t * r.getHeight();
    };

    g.setColour (border);
    g.drawHorizontalLine ((int) yFor (centre), r.getX(), r.getRight());
    for (int q = 1; q < 4; ++q)
        g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) q * 0.25f), r.getY(), r.getBottom());

    g.setColour (textDim);
    g.setFont (juce::Font (10.0f));
    g.drawText (juce::String (centre, 1) + " ms", juce::Rectangle<float> (r.getRight() - 72.0f, yFor (centre) - 13.0f, 70.0f, 12.0f),
                juce::Justification::centredRight, false);

    const double phase = (double) proc.getLfoPhase();
    const int points = 120;
    for (int c = 1; c >= 0; --c)
        for (int k = 0; k < nv; ++k)
        {
            path.clear();
            for (int i = 0; i <= points; ++i)
            {
                const double x = (double) i / points;
                const float px = r.getX() + (float) x * r.getWidth();
                const float py = yFor (tapDelayMs (p, k, c, x));
                if (i == 0)
                    path.startNewSubPath (px, py);
                else
                    path.lineTo (px, py);
            }
            g.setColour (accent.withAlpha (c == 0 ? 0.75f : 0.22f));
            g.strokePath (path, juce::PathStrokeType (c == 0 ? 1.6f : 1.0f));

            const float dx = r.getX() + (float) phase * r.getWidth();
            const float dy = yFor (tapDelayMs (p, k, c, phase));
            const float rad = c == 0 ? 4.5f : 3.0f;
            g.setColour (accent.withAlpha (c == 0 ? 0.25f : 0.1f));
            g.fillEllipse (dx - rad - 2.0f, dy - rad - 2.0f, 2.0f * (rad + 2.0f), 2.0f * (rad + 2.0f));
            g.setColour (c == 0 ? text : accent);
            g.fillEllipse (dx - rad * 0.6f, dy - rad * 0.6f, rad * 1.2f, rad * 1.2f);
        }
}
} // namespace ofx::chorus
