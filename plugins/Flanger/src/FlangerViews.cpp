#include "FlangerViews.h"

#include "FlangerEngine.h"
#include "FlangerIds.h"

#include <complex>

namespace ofx::flanger
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff4fc1b0 };

    double param (juce::AudioProcessorValueTreeState& s, const char* id)
    {
        return (double) s.getRawParameterValue (id)->load();
    }
}

CombView::CombView (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

double CombView::responseDb (double hz, double delayMs, double feedback, double mix, bool invert, bool tape,
                             double centreMs)
{
    const double w = 2.0 * 3.14159265358979 * hz;
    const std::complex<double> zd = std::polar (1.0, -w * delayMs * 0.001);
    const std::complex<double> wet = zd / (1.0 - feedback * zd);
    const std::complex<double> dry = tape ? std::polar (1.0, -w * centreMs * 0.001) : std::complex<double> (1.0, 0.0);
    const auto h = (1.0 - mix) * dry + (invert ? -1.0 : 1.0) * mix * wet;
    return 20.0 * std::log10 (std::max (std::abs (h), 1.0e-4));
}

void CombView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 5.0f);
    r = r.reduced (10.0f, 8.0f);

    const double centre = param (apvts, ids::delay), depth = param (apvts, ids::depth) * 0.01;
    const double feedback = param (apvts, ids::feedback) * 0.01, mix = param (apvts, ids::mix) * 0.01;
    const bool invert = param (apvts, ids::invertMix) > 0.5, tape = param (apvts, ids::tapeMode) > 0.5;
    const int wave = (int) param (apvts, ids::waveform);

    const double lo = 20.0, hi = 20000.0, dbTop = 24.0, dbBottom = -40.0;
    auto yFor = [&] (double db) { return r.getBottom() - (float) ((std::clamp (db, dbBottom, dbTop) - dbBottom) / (dbTop - dbBottom)) * r.getHeight(); };

    g.setColour (border);
    for (double f : { 100.0, 1000.0, 10000.0 })
        g.drawVerticalLine ((int) (r.getX() + std::log (f / lo) / std::log (hi / lo) * r.getWidth()), r.getY(), r.getBottom());
    g.drawHorizontalLine ((int) yFor (0.0), r.getX(), r.getRight());

    const double delays[3] = { centre * Engine::sweepFactor (wave, -1.0, depth), centre * Engine::sweepFactor (wave, 1.0, depth), centre };
    for (int k = 0; k < 3; ++k)
    {
        juce::Path path;
        const int points = 300;
        for (int i = 0; i < points; ++i)
        {
            const double f = lo * std::pow (hi / lo, (double) i / (points - 1));
            const float x = r.getX() + (float) i / (points - 1) * r.getWidth();
            const float y = yFor (responseDb (f, std::max (delays[k], 0.02), feedback, mix, invert, tape, centre));
            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }
        g.setColour (kAccent.withAlpha (k == 2 ? 1.0f : 0.3f));
        g.strokePath (path, juce::PathStrokeType (k == 2 ? 2.0f : 1.0f));
    }
}
} // namespace ofx::flanger