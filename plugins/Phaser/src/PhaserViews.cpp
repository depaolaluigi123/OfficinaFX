#include "PhaserViews.h"

#include "PhaserEngine.h"
#include "PhaserIds.h"

#include <complex>

namespace ofx::phaser
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffd96a8a };

    double param (juce::AudioProcessorValueTreeState& s, const char* id)
    {
        return (double) s.getRawParameterValue (id)->load();
    }

    /** Dry/chain mix magnitude in dB; the allpass stages use the analogue prototype (s^2 - s/Q + 1)/(s^2 + s/Q + 1). */
    double toDb (std::complex<double> chain, double mix)
    {
        const auto h = (1.0 - mix) + mix * chain;
        return 20.0 * std::log10 (std::max (std::abs (h), 1.0e-4));
    }

    /** Classic chain: first order stages (1 - j x) / (1 + j x) with a common corner. */
    double classicDb (double hz, double corner, int stages, double mix)
    {
        const double x = hz / corner;
        return toDb (std::pow (std::complex<double> (1.0, -x) / std::complex<double> (1.0, x), stages), mix);
    }

    double responseDb (double hz, double f0, double step, int notches, double s, double mix, double q)
    {
        std::complex<double> chain (1.0, 0.0);
        for (int k = 0; k < notches; ++k)
        {
            const double fc = f0 * std::exp (((double) k + s) * step);
            const double x = hz / fc;
            const std::complex<double> den (1.0 - x * x, x / q), num (1.0 - x * x, -x / q);
            chain *= num / den;
        }
        return toDb (chain, mix);
    }
} // namespace

TwoWaySwitch::TwoWaySwitch (juce::AudioProcessorValueTreeState& state, const char* id, juce::Colour accent)
{
    auto* param = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id));
    jassert (param != nullptr);
    items = param->choices;
    for (int k = 0; k < 2; ++k)
    {
        auto& b = button[k];
        b.setColour (juce::TextButton::buttonOnColourId, accent);
        b.setColour (juce::TextButton::textColourOnId, background);
        b.setConnectedEdges (k == 0 ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
        b.onClick = [this, k] { attachment->setValueAsCompleteGesture ((float) k); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        for (int k = 0; k < 2; ++k)
            button[k].setToggleState (k == juce::roundToInt (v), juce::dontSendNotification);
    });
    attachment->sendInitialUpdate();
    languageChanged();
}

void TwoWaySwitch::resized()
{
    auto r = getLocalBounds();
    button[0].setBounds (r.removeFromLeft (getWidth() / 2));
    button[1].setBounds (r);
}

void TwoWaySwitch::languageChanged()
{
    for (int k = 0; k < 2; ++k)
        button[k].setButtonText (tr ("choice." + items[k]));
}

NotchView::NotchView (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

void NotchView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 5.0f);
    r = r.reduced (10.0f, 8.0f);

    const int n = std::clamp ((int) std::lround (param (apvts, ids::notches)), 2, Engine::kMaxNotches);
    const double minF = param (apvts, ids::minFreq), maxF = std::max (param (apvts, ids::maxFreq), minF * 1.5);
    const double depth = param (apvts, ids::depth) * 0.01;
    const double mix = param (apvts, ids::wetMode) > 0.5 ? 1.0 : param (apvts, ids::mix) * 0.01;
    const double q = Engine::stageQ (minF, maxF, n);
    double f0 = minF, step = 0.0;
    Engine::stageGeometry (0.0, minF, maxF, n, f0, step);
    const bool classic = (int) std::lround (param (apvts, ids::structure)) == kByStages;
    const int stages = 2 + 2 * (int) std::lround (param (apvts, ids::stages));

    const double lo = 20.0, hi = 20000.0, dbTop = 12.0, dbBottom = -40.0;
    auto yFor = [&] (double db) { return r.getBottom() - (float) ((std::clamp (db, dbBottom, dbTop) - dbBottom) / (dbTop - dbBottom)) * r.getHeight(); };

    g.setColour (border);
    for (double f : { 100.0, 1000.0, 10000.0 })
        g.drawVerticalLine ((int) (r.getX() + std::log (f / lo) / std::log (hi / lo) * r.getWidth()), r.getY(), r.getBottom());
    g.drawHorizontalLine ((int) yFor (0.0), r.getX(), r.getRight());

    const double positions[3] = { 0.5 - 0.5 * depth, 0.5 + 0.5 * depth, 0.5 };
    for (int k = 0; k < 3; ++k)
    {
        juce::Path path;
        const int points = 360;
        for (int i = 0; i < points; ++i)
        {
            const double f = lo * std::pow (hi / lo, (double) i / (points - 1));
            const float x = r.getX() + (float) i / (points - 1) * r.getWidth();
            const float y = yFor (classic ? classicDb (f, minF * std::pow (maxF / minF, positions[k]), stages, mix)
                                          : responseDb (f, f0, step, n, positions[k], mix, q));
            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }
        g.setColour (kAccent.withAlpha (k == 2 ? 1.0f : 0.3f));
        g.strokePath (path, juce::PathStrokeType (k == 2 ? 2.0f : 1.0f));
    }
}
} // namespace ofx::phaser
