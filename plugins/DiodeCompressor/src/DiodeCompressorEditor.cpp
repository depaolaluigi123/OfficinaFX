#include "DiodeCompressorEditor.h"

#include <ofx/core/Translations.h>

namespace ofx::diodecompressor
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff9b82d6 }; // violet
    const juce::Colour kLimit { 0xffd9584a };
}

void BeadLane::setReduction (float db)
{
    db = juce::jlimit (0.0f, range, db);
    shown += (db - shown) * (db > shown ? 0.6f : 0.12f);
    repaint();
}

void BeadLane::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (tr (caption), b.removeFromLeft (50.0f), juce::Justification::centredLeft, false);
    g.setColour (text);
    g.drawText (juce::String (shown, 1) + " dB", b.removeFromRight (58.0f), juce::Justification::centredRight, false);

    const float cy = b.getCentreY();
    g.setColour (juce::Colour (0xff101214));
    g.fillRoundedRectangle (b.withSizeKeepingCentre (b.getWidth(), 12.0f), 6.0f);
    for (int t = 0; t <= 20; ++t) // tick marks
    {
        const float x = b.getRight() - b.getWidth() * (float) t / 20.0f;
        g.setColour (border.brighter (t % 5 == 0 ? 0.5f : 0.1f));
        g.drawLine (x, cy - (t % 5 == 0 ? 10.0f : 7.0f), x, cy - 7.0f + 14.0f * (t % 5 == 0 ? 1.4f : 1.0f), 1.0f);
    }
    const float f = shown / range;
    const float bx = b.getRight() - 6.0f - (b.getWidth() - 12.0f) * f;
    // trail
    juce::ColourGradient trail (colour.withAlpha (0.0f), b.getRight(), cy, colour.withAlpha (0.55f), bx, cy, false);
    g.setGradientFill (trail);
    g.fillRoundedRectangle (juce::Rectangle<float> (bx, cy - 3.0f, b.getRight() - 6.0f - bx, 6.0f), 3.0f);
    // bead with halo
    g.setColour (colour.withAlpha (0.25f));
    g.fillEllipse (bx - 11.0f, cy - 11.0f, 22.0f, 22.0f);
    g.setColour (colour.brighter (0.3f));
    g.fillEllipse (bx - 6.0f, cy - 6.0f, 12.0f, 12.0f);
}

DiodeCompressorEditor::DiodeCompressorEditor (DiodeCompressorProcessor& p)
    : OfxEditorBase (p, 780, 364),
      proc (p),
      header (p.getState(), p.getPresets(), "Diode Compressor", kAccent),
      meterPanel ("panel.meters", kAccent),
      compPanel ("panel.comp", kAccent),
      limPanel ("panel.limiter", kLimit),
      compLane ("m.comp", kAccent, 24.0f),
      limitLane ("m.limit", kLimit, 12.0f)
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 780, 40);

    meterPanel.setBounds (8, 48, 764, 90);
    compPanel.setBounds (8, 146, 500, 210);
    limPanel.setBounds (516, 146, 256, 210);
    for (auto* c : { &meterPanel, &compPanel, &limPanel })
        content.addAndMakeVisible (*c);
    content.addAndMakeVisible (compLane);
    compLane.setBounds (20, 70, 740, 28);
    content.addAndMakeVisible (limitLane);
    limitLane.setBounds (20, 102, 740, 28);

    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c = kAccent)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, c);
        content.addAndMakeVisible (*k);
        k->setBounds (x, y, 76, 92);
        controls.push_back (std::move (k));
    };

    knob (ids::input, "k.input", 16, 166);
    knob (ids::compress, "k.compress", 96, 168);
    knob (ids::ratio, "k.ratio", 176, 168);
    knob (ids::attack, "k.attack", 256, 168);
    knob (ids::releaseComp, "k.release", 336, 168);
    {
        auto c = std::make_unique<OfxChoice> (st, ids::deEss, "c.deess");
        content.addAndMakeVisible (*c);
        c->setBounds (424, 176, 74, 36);
        controls.push_back (std::move (c));
    }
    knob (ids::analog, "k.analog", 16, 262);
    knob (ids::output, "k.output", 96, 262);
    knob (ids::mix, "k.mix", 176, 262);

    {
        auto t = std::make_unique<OfxToggle> (st, ids::limit, "t.limit", kLimit);
        content.addAndMakeVisible (*t);
        t->setBounds (530, 172, 200, 22);
        controls.push_back (std::move (t));
    }
    knob (ids::limitLevel, "k.level", 530, 210, kLimit);
    knob (ids::releaseLimit, "k.release", 620, 210, kLimit);

    finishSetup();
    startTimerHz (30);
}

DiodeCompressorEditor::~DiodeCompressorEditor()
{
    stopTimer();
}

void DiodeCompressorEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    compLane.setReduction (juce::jmax (0.0f, m.take (kMeterGr)));
    limitLane.setReduction (juce::jmax (0.0f, m.take (kMeterGr2)));
    m.take (kMeterInL), m.take (kMeterInR), m.take (kMeterOutL), m.take (kMeterOutR);
}
} // namespace ofx::diodecompressor
