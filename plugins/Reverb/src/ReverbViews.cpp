#include "ReverbViews.h"

#include "ReverbCommon.h"
#include "ReverbEngine.h"
#include "ReverbIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/gui/GraphScale.h>
#include <ofx/gui/Theme.h>

namespace ofx::reverb
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff6fa8dc };

    double param (juce::AudioProcessorValueTreeState& s, const char* id)
    {
        if (auto* v = s.getRawParameterValue (id))
            return (double) v->load();
        return 0.0;
    }

    /** Shelf shape normalised to 0..1 (0 = untouched band, 1 = full shelf gain). */
    double shelfWeight (dsp::BiquadType type, double f0, double hz, double fs)
    {
        const auto c = dsp::makeBiquadCoeffs (type, fs, f0, 0.7071, 12.0);
        return std::clamp (20.0 * std::log10 (std::max (1.0e-6, dsp::biquadMagnitude (c, fs, hz))) / 12.0, 0.0, 1.0);
    }
} // namespace

// ------------------------------------------------------------------------------------------ DecayView
DecayView::DecayView (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

void DecayView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 5.0f);
    auto plot = r.reduced (34.0f, 14.0f);
    plot.removeFromBottom (6.0f);

    const int algo = (int) param (apvts, ids::algorithm);
    const auto b = ReverbEngine::resolveBands (algo, (int) param (apvts, ids::plateType), param (apvts, ids::damper) * 0.01,
                                               param (apvts, ids::decay), param (apvts, ids::lowRatio),
                                               param (apvts, ids::highRatio), param (apvts, ids::highFreq));
    const double lowF = param (apvts, ids::lowFreq);
    const double fs = 48000.0;

    const gui::LogScale fscale { 30.0, 20000.0 };
    const double rtLo = std::max (0.02, b.decay / 6.0), rtHi = b.decay * 2.5;
    auto yFor = [&] (double rt)
    {
        const double n = std::log (std::clamp (rt, rtLo, rtHi) / rtLo) / std::log (rtHi / rtLo);
        return plot.getBottom() - (float) n * plot.getHeight();
    };

    // grid
    g.setFont (juce::Font (10.0f));
    for (int gi = 0; gi < 4; ++gi)
    {
        const double rt = rtLo * std::pow (rtHi / rtLo, ((double) gi + 0.5) / 4.0);
        const float y = yFor (rt);
        g.setColour (border);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (rt, rt < 1.0 ? 2 : 1) + "s", juce::Rectangle<float> (r.getX(), y - 6.0f, 30.0f, 12.0f),
                    juce::Justification::centredRight, false);
    }
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        const float x = plot.getX() + fscale.toNorm (f) * plot.getWidth();
        g.setColour (border);
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (x - 15.0f, plot.getBottom() - 1.0f, 30.0f, 10.0f), juce::Justification::centred,
                    false);
    }

    // RT60(f): the loop loss (dB per second) is the mid loss plus the two shelf contributions
    juce::Path path;
    const int steps = 160;
    for (int i = 0; i <= steps; ++i)
    {
        const double f = fscale.fromNorm ((float) i / (float) steps);
        const double wl = 1.0 - shelfWeight (dsp::BiquadType::HighShelf, lowF, f, fs); // low shelf weight
        const double wh = shelfWeight (dsp::BiquadType::HighShelf, b.highFreq, f, fs);
        const double loss = (1.0 / b.decay) * (1.0 + (1.0 / b.lowRatio - 1.0) * wl + (1.0 / b.highRatio - 1.0) * wh);
        const double rt = 1.0 / std::max (1.0e-6, loss);
        const float x = plot.getX() + (float) i / (float) steps * plot.getWidth();
        if (i == 0)
            path.startNewSubPath (x, yFor (rt));
        else
            path.lineTo (x, yFor (rt));
    }
    g.setColour (kAccent);
    g.strokePath (path, juce::PathStrokeType (2.0f));
    g.setColour (kAccent.withAlpha (0.14f));
    juce::Path fill (path);
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.lineTo (plot.getX(), plot.getBottom());
    fill.closeSubPath();
    g.fillPath (fill);

    g.setColour (text);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText (tr ("v.decayCurve"), r.reduced (8.0f, 2.0f).removeFromTop (14.0f), juce::Justification::topRight, false);
}

// ------------------------------------------------------------------------------------------ TimelineView
TimelineView::TimelineView (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

void TimelineView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 5.0f);
    auto plot = r.reduced (12.0f, 14.0f);
    plot.removeFromBottom (8.0f);

    const gui::LogScale tscale { 1.0, 12000.0 }; // milliseconds
    auto xFor = [&] (double ms) { return plot.getX() + tscale.toNorm (std::max (1.0, ms)) * plot.getWidth(); };
    auto yFor = [&] (double db) { return plot.getY() + (float) (std::clamp (-db, 0.0, 60.0) / 60.0) * plot.getHeight(); };

    g.setFont (juce::Font (10.0f));
    for (double ms : { 10.0, 100.0, 1000.0, 10000.0 })
    {
        const float x = xFor (ms);
        g.setColour (border);
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (textDim);
        g.drawText (ms >= 1000.0 ? juce::String ((int) (ms / 1000.0)) + " s" : juce::String ((int) ms) + " ms",
                    juce::Rectangle<float> (x - 22.0f, plot.getBottom() + 0.0f, 44.0f, 10.0f), juce::Justification::centred,
                    false);
    }
    for (double db : { 0.0, -20.0, -40.0 })
    {
        g.setColour (border);
        g.drawHorizontalLine ((int) yFor (db), plot.getX(), plot.getRight());
    }

    const int algo = (int) param (apvts, ids::algorithm);
    const double pre = param (apvts, ids::preDelaySync) > 0.5 ? 0.0 : param (apvts, ids::preDelay);
    const double dist = param (apvts, ids::distance) * 0.01;
    const double var = param (apvts, ids::roomVariation) * 0.01;
    const double scale = 0.5 * std::pow (4.0, param (apvts, ids::roomSize) * 0.01);
    const int model = (int) param (apvts, ids::erModel);
    const double earlyDb = param (apvts, ids::earlyLevel) - 0.5 * dist * 6.0;
    const double tailDb = param (apvts, ids::tailLevel);

    // pre-delay marker
    if (pre > 1.0)
    {
        g.setColour (textDim);
        g.drawVerticalLine ((int) xFor (pre), plot.getY(), plot.getBottom());
    }

    // early reflections
    const auto& pat = ReverbEngine::erPatternTable()[(size_t) std::clamp (model, 0, (int) kNumErModels - 1)];
    for (int k = 0; k < pat.count; ++k)
    {
        const auto& t = pat.taps[(size_t) k];
        const double ms = pre + t.timeMs * (1.0 + 0.25 * var * t.jitterT) * scale + dist * 8.0;
        const double g2 = t.gain * (1.0 + 0.3 * var * t.jitterG);
        const double db = earlyDb + 20.0 * std::log10 (std::max (1.0e-4, std::abs (g2))) + 8.0;
        g.setColour ((t.pan < 0.0 ? copper : sage).withAlpha (0.9f));
        const float x = xFor (ms);
        g.drawLine (x, plot.getBottom(), x, yFor (std::min (db, 0.0)), 2.0f);
    }

    // tail: straight decay line in dB (60 dB over the RT60) or the shaped envelope
    const auto b = ReverbEngine::resolveBands (algo, (int) param (apvts, ids::plateType), param (apvts, ids::damper) * 0.01,
                                               param (apvts, ids::decay), param (apvts, ids::lowRatio),
                                               param (apvts, ids::highRatio), param (apvts, ids::highFreq));
    const double start = pre + 12.0 + 20.0 * param (apvts, ids::size) * 0.01;
    const double top = std::min (0.0, tailDb);
    juce::Path tail;
    const int steps = 120;
    for (int i = 0; i <= steps; ++i)
    {
        const double u = (double) i / (double) steps;
        const double ms = start * std::pow (12000.0 / start, u);
        const double t = (ms - start) * 0.001; // seconds since the tail start
        double db;
        if (algo == kReverse)
            db = t < b.window ? top - 40.0 * (1.0 - t / b.window) : -200.0;
        else if (algo == kGated)
            db = t < b.window ? top : -200.0;
        else if (algo == kNonLinear)
            db = t < b.window ? top + 20.0 * std::log10 (std::max (1.0e-4, 1.0 - t / b.window)) : -200.0;
        else if (algo == kBloom) // the swell, then the decay
        {
            const double w = ofx::dsp::BloomFir::window (b.decay);
            const double s = std::sin (1.5707963267948966 * std::clamp (t / w, 0.0, 1.0));
            db = t < w ? top + 20.0 * std::log10 (std::max (1.0e-2, s * s)) : top - 60.0 * (t - w) / b.decay;
        }
        else
            db = top - 60.0 * t / b.decay;
        const float x = xFor (ms);
        const float y = yFor (db);
        if (i == 0)
            tail.startNewSubPath (x, y);
        else
            tail.lineTo (x, y);
    }
    g.setColour (kAccent);
    g.strokePath (tail, juce::PathStrokeType (2.0f));
    g.setColour (text);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText (tr ("v.timeline"), r.reduced (8.0f, 2.0f).removeFromTop (14.0f), juce::Justification::topRight, false);
}
} // namespace ofx::reverb
