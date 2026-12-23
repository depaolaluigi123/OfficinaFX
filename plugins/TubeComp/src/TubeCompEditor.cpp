#include "TubeCompEditor.h"

#include <ofx/core/Translations.h>

namespace ofx::tubecomp
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffc9a35a }; // brass
    constexpr float kRange = 20.0f;
}

void TubeBar::setReduction (float db)
{
    db = juce::jlimit (0.0f, kRange, db);
    shown += (db - shown) * (db > shown ? 0.5f : 0.1f);
    repaint();
}

void TubeBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (tr (caption), b.removeFromBottom (14.0f), juce::Justification::centred, false);
    g.setColour (text);
    g.drawText (juce::String (shown, 1), b.removeFromBottom (14.0f), juce::Justification::centred, false);

    const auto tube = b.reduced (b.getWidth() * 0.22f, 2.0f);
    const float r = tube.getWidth() * 0.5f;
    g.setColour (juce::Colour (0xff0e0f11));
    g.fillRoundedRectangle (tube, r);
    const float f = shown / kRange;
    auto lit = tube.reduced (3.0f);
    lit = lit.withHeight (lit.getHeight() * f);
    if (f > 0.002f)
    {
        juce::ColourGradient grad (kAccent.brighter (0.4f), lit.getX(), lit.getY(), meterHigh, lit.getX(), lit.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (lit, juce::jmin (r - 3.0f, lit.getHeight() * 0.5f));
        g.setColour (kAccent.withAlpha (0.18f));
        g.fillRoundedRectangle (tube.expanded (3.0f), r + 3.0f);
    }
    g.setColour (border.brighter (0.3f));
    g.drawRoundedRectangle (tube, r, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (0.12f)); // glass highlight
    g.fillRoundedRectangle (tube.getX() + 4.0f, tube.getY() + 6.0f, 3.0f, tube.getHeight() - 12.0f, 1.5f);
    for (int t = 1; t < 5; ++t) // scale ticks
    {
        const float y = tube.getY() + tube.getHeight() * (float) t / 5.0f;
        g.setColour (textDim.withAlpha (0.6f));
        g.fillRect (tube.getRight() + 3.0f, y, 4.0f, 1.0f);
    }
}

TubeCompEditor::TubeCompEditor (TubeCompProcessor& p)
    : OfxEditorBase (p, 840, 404),
      proc (p),
      header (p.getState(), p.getPresets(), "Tube Comp", kAccent),
      ch1Panel ("panel.ch1", kAccent),
      ch2Panel ("panel.ch2", kAccent),
      tubePanel ("panel.tubes", kAccent),
      globalPanel ("panel.global", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 840, 40);

    ch1Panel.setBounds (8, 48, 270, 236);
    tubePanel.setBounds (286, 48, 268, 236);
    ch2Panel.setBounds (562, 48, 270, 236);
    globalPanel.setBounds (8, 292, 824, 104);
    for (auto* c : { &ch1Panel, &ch2Panel, &tubePanel, &globalPanel })
        content.addAndMakeVisible (*c);

    content.addAndMakeVisible (tube1);
    tube1.setBounds (296, 74, 60, 200);
    content.addAndMakeVisible (tube2);
    tube2.setBounds (362, 74, 60, 200);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (450, 74, 40, 200);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (500, 74, 40, 200);

    auto knob = [&] (const char* id, const char* key, int x, int y)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, kAccent);
        content.addAndMakeVisible (*k);
        k->setBounds (x, y, 64, 94);
        controls.push_back (std::move (k));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, 36);
        controls.push_back (std::move (c));
    };

    for (int c = 0; c < 2; ++c)
    {
        const int x0 = c == 0 ? 12 : 566;
        knob (c == 0 ? ids::inputL : ids::inputR, "k.input", x0, 80);
        knob (c == 0 ? ids::thresholdL : ids::thresholdR, "k.threshold", x0 + 66, 80);
        knob (c == 0 ? ids::timeConstantL : ids::timeConstantR, "k.time", x0 + 132, 80);
        knob (c == 0 ? ids::outputL : ids::outputR, "k.output", x0 + 198, 80);
    }
    choice (ids::link, "c.link", 24, 320, 150);
    choice (ids::character, "c.character", 190, 320, 120);
    knob (ids::drive, "k.drive", 600, 298);
    knob (ids::mix, "k.mix", 690, 298);

    finishSetup();
    startTimerHz (30);
}

TubeCompEditor::~TubeCompEditor()
{
    stopTimer();
}

void TubeCompEditor::refreshFromMeters()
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
    tube1.setReduction (juce::jmax (0.0f, m.take (kMeterGr)));
    tube2.setReduction (juce::jmax (0.0f, m.take (kMeterGr2)));
}
} // namespace ofx::tubecomp
