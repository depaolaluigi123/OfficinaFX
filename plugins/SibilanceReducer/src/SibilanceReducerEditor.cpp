#include "SibilanceReducerEditor.h"

#include "SibilanceReducerIds.h"

namespace ofx::sibilancereducer
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffc9a0dc }; // soft violet for this plugin
    const juce::Colour kDetect { 0xff6fa8d6 };
}

// ---------------------------------------------------------------------------------------- BandView
BandView::BandView (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    setInterceptsMouseClicks (false, false);
}

float BandView::value (const char* id) const
{
    return apvts.getRawParameterValue (id)->load();
}

void BandView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    const auto plot = r.reduced (12.0f, 8.0f).withTrimmedBottom (14.0f);
    auto xOf = [&] (double hz) { return plot.getX() + plot.getWidth() * scale.toNorm (hz); };

    g.setFont (juce::Font (10.0f));
    for (double hz : { 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 })
    {
        const float x = xOf (hz);
        g.setColour (border);
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (textDim);
        g.drawText (hz >= 1000.0 ? juce::String (hz / 1000.0, 0) + "k" : juce::String (hz, 0),
                    (int) x - 20, (int) plot.getBottom() + 1, 40, 12, juce::Justification::centred, false);
    }

    auto region = [&] (double lo, double hi, juce::Colour c, float top, float bottom, const juce::String& caption)
    {
        const float x0 = xOf (std::min (lo, hi)), x1 = xOf (std::max (lo, hi));
        const juce::Rectangle<float> rect (x0, plot.getY() + top, std::max (2.0f, x1 - x0), bottom - top);
        g.setColour (c.withAlpha (0.22f));
        g.fillRect (rect);
        g.setColour (c);
        g.drawRect (rect, 1.5f);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText (caption, rect.toNearestInt().reduced (4, 2), juce::Justification::topLeft, false);
    };

    const double dLo = value (ids::detLow), dHi = value (ids::detHigh);
    const bool link = value (ids::linkBands) > 0.5f;
    const double sLo = link ? dLo : value (ids::suppLow), sHi = link ? dHi : value (ids::suppHigh);
    const float half = plot.getHeight() * 0.5f;
    region (dLo, dHi, kDetect, 0.0f, half - 3.0f, tr ("graph.detect"));
    region (sLo, sHi, kAccent, half + 3.0f, plot.getHeight(), tr ("graph.suppress"));

    // reduction readout
    g.setColour (reduction > 0.05f ? meterHigh : textDim);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("-" + juce::String (reduction, 1) + " dB", getLocalBounds().reduced (14, 6),
                juce::Justification::topRight, false);
}

// ---------------------------------------------------------------------------------------- Editor
SibilanceReducerEditor::SibilanceReducerEditor (SibilanceReducerProcessor& p)
    : OfxEditorBase (p, 780, 400),
      proc (p),
      header (p.getState(), p.getPresets(), "Sibilance Reducer", kAccent),
      view (p.getState()),
      detPanel ("panel.detection", kDetect),
      suppPanel ("panel.suppression", kAccent),
      dynPanel ("panel.dynamics", kAccent),
      meterPanel ("panel.meters", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      grMeter (OfxMeter::Kind::Reduction, 1, "m.gr", kAccent)
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 780, 40);
    content.addAndMakeVisible (view);
    view.setBounds (8, 48, 684, 96);

    detPanel.setBounds (8, 152, 232, 240);
    suppPanel.setBounds (248, 152, 200, 240);
    dynPanel.setBounds (456, 152, 236, 240);
    meterPanel.setBounds (700, 48, 72, 344);
    for (auto* c : { &detPanel, &suppPanel, &dynPanel, &meterPanel })
        content.addAndMakeVisible (*c);

    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c, int w = 66, int h = 86)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, c);
        content.addAndMakeVisible (*k);
        k->setBounds (x, y, w, h);
        controls.push_back (std::move (k));
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w, juce::Colour c)
    {
        auto t = std::make_unique<OfxToggle> (st, id, key, c);
        content.addAndMakeVisible (*t);
        t->setBounds (x, y, w, 20);
        controls.push_back (std::move (t));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, 34);
        controls.push_back (std::move (c));
    };

    knob (ids::detLow, "k.detLow", 14, 180, kDetect);
    knob (ids::detHigh, "k.detHigh", 82, 180, kDetect);
    knob (ids::threshold, "k.threshold", 150, 180, kDetect);
    knob (ids::ratio, "k.ratio", 14, 276, kDetect);
    knob (ids::range, "k.range", 82, 276, kDetect);
    toggle (ids::autoThreshold, "t.auto", 140, 290, 96, kDetect);

    knob (ids::suppLow, "k.suppLow", 256, 180, kAccent);
    knob (ids::suppHigh, "k.suppHigh", 326, 180, kAccent);
    toggle (ids::linkBands, "t.link", 262, 276, 80, kAccent);
    choice (ids::mode, "c.mode", 256, 306, 88);
    choice (ids::filterShape, "c.shape", 350, 306, 92);

    knob (ids::attack, "k.attack", 462, 180, kAccent);
    knob (ids::release, "k.release", 530, 180, kAccent);
    knob (ids::lookahead, "k.lookahead", 598, 180, kAccent);
    knob (ids::mix, "k.mix", 462, 276, kAccent);
    knob (ids::outGain, "k.output", 530, 276, kAccent);
    choice (ids::listen, "c.listen", 600, 296, 86);

    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (703, 74, 22, 300);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (727, 74, 22, 300);
    content.addAndMakeVisible (grMeter);
    grMeter.setBounds (751, 74, 18, 300);

    finishSetup();
    startTimerHz (30);
}

SibilanceReducerEditor::~SibilanceReducerEditor()
{
    stopTimer();
}

void SibilanceReducerEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    inMeter.setValue (0, level (kMeterInL));
    inMeter.setValue (1, level (kMeterInR));
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
    const float gr = juce::jmax (0.0f, m.take (kMeterReduction));
    grMeter.setValue (0, gr);
    view.setReduction (gr);
}
} // namespace ofx::sibilancereducer
