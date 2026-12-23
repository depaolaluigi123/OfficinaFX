#include "TremoloVibratoPanViews.h"

#include "TremoloVibratoPanEngine.h"
#include "TremoloVibratoPanIds.h"

namespace ofx::tremolovibratopan
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffd9b44a };

    double param (juce::AudioProcessorValueTreeState& s, const char* id)
    {
        return (double) s.getRawParameterValue (id)->load();
    }
} // namespace

LfoView::LfoView (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

double LfoView::shapeAt (int waveform, double x) noexcept
{
    const double p = x - std::floor (x);
    switch (waveform)
    {
        case kTriangle: return p < 0.25 ? 4.0 * p : p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0;
        case kSquare: return p < 0.5 ? 1.0 : -1.0;
        case kSaw: return 2.0 * p - 1.0;
        case kSampleHold:
        case kSmoothRandom:
        {
            static constexpr double pattern[4] = { 0.7, -0.4, 0.2, -0.9 };
            const int i = (int) std::floor (x);
            const double a = pattern[(i & 3)], b = pattern[((i + 1) & 3)];
            if (waveform == kSampleHold)
                return a;
            return a + (b - a) * (0.5 - 0.5 * std::cos (dsp::kPi * p));
        }
        default: return std::sin (2.0 * dsp::kPi * p);
    }
}

void LfoView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 5.0f);
    r = r.reduced (10.0f, 8.0f);

    const int wave = (int) param (apvts, ids::waveform);
    const bool am = param (apvts, ids::amOn) > 0.5, fm = param (apvts, ids::fmOn) > 0.5, pan = param (apvts, ids::panOn) > 0.5;
    const double amDepth = param (apvts, ids::amDepth) * 0.01, amPhase = param (apvts, ids::amPhase) / 360.0;
    const double fmPhase = param (apvts, ids::fmPhase) / 360.0, fmRel = param (apvts, ids::fmDepth) / 400.0;
    const double panRange = param (apvts, ids::panRange) * 0.01, panCenter = param (apvts, ids::panCenter) * 0.01;
    const double xf = param (apvts, ids::xFactor);

    g.setColour (border);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    g.drawVerticalLine ((int) r.getCentreX(), r.getY(), r.getBottom());

    auto draw = [&] (juce::Colour colour, bool dashed, auto fn)
    {
        juce::Path path;
        const int points = 400;
        for (int i = 0; i < points; ++i)
        {
            const double x = 2.0 * (double) i / (points - 1);
            const float px = r.getX() + (float) (x / 2.0) * r.getWidth();
            const float py = r.getCentreY() - (float) std::clamp (fn (x), -1.0, 1.0) * r.getHeight() * 0.5f;
            if (i == 0)
                path.startNewSubPath (px, py);
            else
                path.lineTo (px, py);
        }
        g.setColour (colour);
        if (dashed)
        {
            juce::Path dashedPath;
            const float dashes[] = { 5.0f, 4.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashedPath, path, dashes, 2);
            g.fillPath (dashedPath);
        }
        else
            g.strokePath (path, juce::PathStrokeType (1.5f));
    };

    draw (kAccent.withAlpha (0.35f), true, [&] (double x) { return shapeAt (wave, x); });
    if (am)
        draw (kAccent, false, [&] (double x) { return 2.0 * Engine::amGain (amDepth, shapeAt (wave, x + amPhase)) - 1.0; });
    if (fm)
        draw (copper, false, [&] (double x) { return fmRel * 2.0 * shapeAt (wave, x + fmPhase) + 0.0; });
    if (pan)
        draw (juce::Colour (0xff8fd0a0), false, [&] (double x) { return panCenter + panRange * shapeAt (wave, x * xf); });
}
} // namespace ofx::tremolovibratopan
