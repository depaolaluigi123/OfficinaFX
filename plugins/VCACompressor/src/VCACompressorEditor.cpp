#include "VCACompressorEditor.h"

#include <ofx/core/Translations.h>

namespace ofx::vcacompressor
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff5fb3c9 }; // cool teal for this plugin
    constexpr float kRange = 20.0f;
    constexpr float kSweepDeg = 68.0f;
}

void NeedleMeter::setReduction (float db)
{
    db = juce::jlimit (0.0f, kRange, db);
    shown += (db - shown) * (db > shown ? 0.55f : 0.14f);
    if (db >= peak)
    {
        peak = db;
        holdCounter = 45;
    }
    else if (--holdCounter <= 0)
        peak = juce::jmax (db, peak - 0.3f);
    repaint();
}

void NeedleMeter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101214));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (border);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    const float cx = b.getCentreX(), cy = b.getBottom() - 22.0f;
    const float radius = juce::jmin (b.getWidth() * 0.5f - 14.0f, cy - 22.0f);
    auto pointAt = [&] (float f, float r)
    {
        const float a = juce::degreesToRadians (-kSweepDeg + 2.0f * kSweepDeg * f);
        return juce::Point<float> (cx + std::sin (a) * r, cy - std::cos (a) * r);
    };

    // coloured band under the scale: calm, warm, hot
    for (int s = 0; s < 40; ++s)
    {
        const float f0 = (float) s / 40.0f, f1 = (float) (s + 1) / 40.0f;
        juce::Path seg;
        seg.startNewSubPath (pointAt (f0, radius - 4.0f));
        seg.lineTo (pointAt (f0, radius - 9.0f));
        seg.lineTo (pointAt (f1, radius - 9.0f));
        seg.lineTo (pointAt (f1, radius - 4.0f));
        seg.closeSubPath();
        g.setColour (f0 < 0.5f ? meterLow : f0 < 0.75f ? meterMid : meterHigh);
        g.fillPath (seg);
    }

    g.setFont (juce::Font (10.0f));
    for (int t = 0; t <= 20; ++t)
    {
        const float f = (float) t / kRange;
        const bool major = t % 4 == 0;
        g.setColour (major ? text : textDim);
        g.drawLine ({ pointAt (f, radius), pointAt (f, radius - (major ? 4.0f : 2.0f)) }, major ? 1.6f : 1.0f);
        if (major)
        {
            const auto p = pointAt (f, radius + 9.0f);
            g.setColour (textDim);
            g.drawText (juce::String (t), juce::Rectangle<float> (p.x - 12.0f, p.y - 7.0f, 24.0f, 14.0f),
                        juce::Justification::centred, false);
        }
    }

    // peak marker
    {
        const auto p0 = pointAt (peak / kRange, radius + 1.0f), p1 = pointAt (peak / kRange, radius - 11.0f);
        g.setColour (kAccent.withAlpha (0.8f));
        g.drawLine ({ p0, p1 }, 2.0f);
    }

    // needle: thin tapered line plus hub
    const auto tip = pointAt (shown / kRange, radius - 3.0f);
    g.setColour (juce::Colour (0xffe9ecef));
    g.drawLine ({ { cx, cy }, tip }, 2.0f);
    g.setColour (kAccent);
    g.fillEllipse (cx - 6.0f, cy - 6.0f, 12.0f, 12.0f);
    g.setColour (juce::Colour (0xff101214));
    g.fillEllipse (cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);

    g.setColour (textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText (tr ("m.gr"), b.withTrimmedTop (b.getHeight() * 0.28f).withHeight (16.0f), juce::Justification::centred, false);
    g.setColour (text);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText (juce::String (shown, 1), juce::Rectangle<float> (b.getX(), b.getBottom() - 18.0f, b.getWidth(), 18.0f),
                juce::Justification::centred, false);
}

VCACompressorEditor::VCACompressorEditor (VCACompressorProcessor& p)
    : OfxEditorBase (p, 800, 400),
      proc (p),
      header (p.getState(), p.getPresets(), "VCA Compressor", kAccent),
      meterPanel ("panel.meter", kAccent),
      dynPanel ("panel.dynamics", kAccent),
      detPanel ("panel.detector", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);

    meterPanel.setBounds (8, 48, 300, 196);
    dynPanel.setBounds (316, 48, 476, 196);
    detPanel.setBounds (8, 252, 784, 140);
    for (auto* c : { &meterPanel, &dynPanel, &detPanel })
        content.addAndMakeVisible (*c);

    content.addAndMakeVisible (needle);
    needle.setBounds (16, 74, 226, 160);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (248, 74, 26, 160);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (276, 74, 26, 160);

    auto knob = [&] (const char* id, const char* key, int x, int y)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, kAccent);
        content.addAndMakeVisible (*k);
        k->setBounds (x, y, 72, 92);
        controls.push_back (std::move (k));
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w)
    {
        auto t = std::make_unique<OfxToggle> (st, id, key, kAccent);
        content.addAndMakeVisible (*t);
        t->setBounds (x, y, w, 20);
        controls.push_back (std::move (t));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, 36);
        controls.push_back (std::move (c));
    };

    knob (ids::threshold, "k.threshold", 326, 76);
    knob (ids::ratio, "k.ratio", 402, 76);
    knob (ids::attack, "k.attack", 478, 76);
    knob (ids::release, "k.release", 554, 76);
    knob (ids::makeup, "k.makeup", 630, 76);
    knob (ids::outGain, "k.output", 706, 76);
    toggle (ids::autoRelease, "t.auto", 536, 176, 70);
    toggle (ids::autoMakeup, "t.automakeup", 630, 176, 120);
    toggle (ids::scTilt, "t.scTilt", 326, 176, 200);

    choice (ids::model, "c.model", 18, 284, 100);
    choice (ids::knee, "c.knee", 128, 284, 100);
    choice (ids::detectorTopology, "c.topology", 238, 284, 130);
    choice (ids::scHpf, "c.hpf", 378, 284, 100);
    choice (ids::linkMode, "c.link", 488, 284, 100);
    knob (ids::mix, "k.mix", 620, 270);
    knob (ids::analog, "k.analog", 696, 270);

    finishSetup();
    startTimerHz (30);
}

VCACompressorEditor::~VCACompressorEditor()
{
    stopTimer();
}

void VCACompressorEditor::refreshFromMeters()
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
    needle.setReduction (juce::jmax (0.0f, m.take (kMeterGr)));
}
} // namespace ofx::vcacompressor
