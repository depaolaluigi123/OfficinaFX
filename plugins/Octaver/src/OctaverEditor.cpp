#include "OctaverEditor.h"

#include <ofx/gui/Theme.h>

namespace ofx::octaver
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffb18ad6 };
    const char* kVoiceKeys[kVoices] = { "v.sub2", "v.sub1", "v.dry", "v.up1", "v.up2" };
}

void LadderView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    auto get = [this] (const char* id) { return (double) proc.getState().getRawParameterValue (id)->load(); };
    const float colW = b.getWidth() / (float) kVoices;
    const bool poly = get (ids::engine) > 0.5;
    for (int v = 0; v < kVoices; ++v)
    {
        auto col = juce::Rectangle<float> (b.getX() + colW * (float) v, b.getY(), colW, b.getHeight()).reduced (8.0f, 6.0f);
        const bool on = get (ids::on[v]) > 0.5 && get (ids::level[v]) > 0.0;
        const double level = get (ids::level[v]) * 0.01, pan = get (ids::pan[v]) * 0.01;
        // a wave whose period doubles for every octave down
        const double cycles = std::pow (2.0, v - 2) * 3.0;
        auto wave = col.withTrimmedBottom (16.0f).withTrimmedTop (10.0f);
        const float amp = on ? 2.0f + wave.getHeight() * 0.3f * (float) std::min (1.5, level) : 0.0f;
        juce::Path p;
        for (int i = 0; i <= 120; ++i)
        {
            const double t = i / 120.0;
            const float x = wave.getX() + wave.getWidth() * (float) t;
            const float y = wave.getCentreY() - amp * (float) std::sin (juce::MathConstants<double>::twoPi * cycles * t);
            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        g.setColour (on ? (v == kDry ? text : kAccent) : border);
        g.strokePath (p, juce::PathStrokeType (1.6f));
        const float dot = col.getCentreX() + (float) pan * col.getWidth() * 0.45f;
        g.drawHorizontalLine ((int) (col.getBottom() - 6.0f), col.getX() + 4.0f, col.getRight() - 4.0f);
        g.fillEllipse (dot - 3.5f, col.getBottom() - 9.5f, 7.0f, 7.0f);
    }
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f));
    g.drawText (ofx::tr (poly ? "t.polyHint" : "t.monoHint"), b.reduced (8.0f, 3.0f), juce::Justification::topLeft, false);
}

OctaverEditor::OctaverEditor (OctaverProcessor& p)
    : OfxEditorBase (p, 700, 544),
      proc (p),
      header (p.getState(), p.getPresets(), "Octaver", kAccent),
      panelVoices ("p.voices", kAccent),
      panelSubs ("p.subs", kAccent),
      panelDirect ("p.direct", kAccent),
      panelOut ("p.output", kAccent),
      view (p),
      engineSelect (p.getState(), ids::engine, kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    auto knob = [&] (const char* id, const char* key, int x, int y)
    {
        knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), id, key, kAccent));
        place (*knobs.back(), x, y, 62, 88);
    };
    place (header, 0, 0, 700, 40);
    place (panelVoices, 8, 48, 684, 336);
    place (view, 16, 72, 668, 102);
    for (int v = 0; v < kVoices; ++v)
    {
        const int x = 16 + v * 134;
        switches.push_back (std::make_unique<uikit::LampSwitch> (p.getState(), ids::on[v], kVoiceKeys[v], kAccent));
        place (*switches.back(), x + 8, 180, 116, 22);
        knob (ids::level[v], "k.level", x + 34, 204);
        knob (ids::pan[v], "k.pan", x + 34, 294);
    }
    place (panelSubs, 8, 392, 244, 144);
    place (engineSelect, 464, 50, 220, 20); // header row of the voices panel: it must be seen at once
    knob (ids::subTone, "k.subTone", 24, 436);
    knob (ids::subDrive, "k.subDrive", 98, 436);
    knob (ids::sensitivity, "k.sensitivity", 172, 436);
    place (panelDirect, 260, 392, 172, 144);
    knob (ids::lowCut, "k.lowCut", 274, 436);
    knob (ids::upTone, "k.upTone", 354, 436);
    place (panelOut, 440, 392, 252, 144);
    knob (ids::mix, "k.mix", 454, 436);
    knob (ids::output, "k.output", 528, 436);
    place (meterIn, 608, 418, 34, 110);
    place (meterOut, 648, 418, 34, 110);
    finishSetup();
    timerCallback();
    startTimerHz (20);
}

void OctaverEditor::timerCallback()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot) { const float v = m.take (slot); return v < -150.0f ? -100.0f : v; };
    meterIn.setValue (0, level (kMeterInL));
    meterIn.setValue (1, level (kMeterInR));
    meterOut.setValue (0, level (kMeterOutL));
    meterOut.setValue (1, level (kMeterOutR));
    view.repaint();
}
} // namespace ofx::octaver
