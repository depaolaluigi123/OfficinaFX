#include "RotarySpeakerEditor.h"

#include "RotarySpeakerIds.h"

#include <ofx/gui/Theme.h>

namespace ofx::rotary
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffc99a62 };
}

void RotorView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    const double micAngle = proc.getState().getRawParameterValue (ids::angle)->load();
    const double distance = proc.getState().getRawParameterValue (ids::distance)->load() * 0.01;
    for (int k = 0; k < 2; ++k)
    {
        auto cell = juce::Rectangle<float> (b.getX() + b.getWidth() * 0.5f * (float) k, b.getY(), b.getWidth() * 0.5f, b.getHeight());
        g.setColour (textDim);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText (ofx::tr (k == 0 ? "l.horn" : "l.drum"), cell.removeFromTop (18.0f), juce::Justification::centred, false);
        g.drawText (juce::String (proc.getRotorHz (k), 2) + " Hz", cell.removeFromBottom (18.0f), juce::Justification::centred, false);
        const float radius = std::min (cell.getWidth(), cell.getHeight()) * 0.33f;
        const juce::Point<float> c (cell.getCentreX(), cell.getCentreY() - 8.0f);
        g.setColour (border);
        g.drawEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, 1.5f);
        const float a = (float) rotorDirection (k, proc.getRotorPhase (k), micAngle);
        auto at = [&] (float ang, float r) { return uikit::onCircle (c, r, ang); };
        juce::Path shape;
        if (k == 0) // two opposite bells on an arm
        {
            for (int side = 0; side < 2; ++side)
            {
                const float s = a + juce::MathConstants<float>::pi * (float) side;
                shape.startNewSubPath (at (s - 1.2f, radius * 0.14f));
                shape.lineTo (at (s - 0.3f, radius * 0.9f));
                shape.lineTo (at (s + 0.3f, radius * 0.9f));
                shape.lineTo (at (s + 1.2f, radius * 0.14f));
                shape.closeSubPath();
            }
        }
        else // a drum with one scoop
        {
            shape.startNewSubPath (c);
            shape.addCentredArc (c.x, c.y, radius * 0.86f, radius * 0.86f, 0.0f, a + 0.75f, a + 5.53f, false);
            shape.closeSubPath();
        }
        g.setColour (kAccent.withAlpha (k == 0 && false ? 0.5f : 0.75f));
        g.fillPath (shape);
        if (k == 0)
        {
            g.setColour (text); // the sounding bell
            const auto m = at (a, radius * 0.9f);
            g.fillEllipse (m.x - 3.0f, m.y - 3.0f, 6.0f, 6.0f);
        }
        g.setColour (panelRaised);
        g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
        const float micR = radius * (1.12f + 0.35f * (float) distance);
        for (int m = 0; m < 2; ++m)
        {
            const float ma = (float) micDirection (m, micAngle);
            const auto p = at (ma, micR);
            g.setColour (text);
            g.fillEllipse (p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f);
            g.setColour (textDim);
            g.drawText (m == 0 ? "L" : "R", juce::Rectangle<float> (14.0f, 12.0f).withCentre ({ p.x + (m == 0 ? -11.0f : 11.0f), p.y }),
                        juce::Justification::centred, false);
        }
    }
}

RotaryEditor::RotaryEditor (RotaryProcessor& p)
    : OfxEditorBase (p, 784, 474),
      proc (p),
      header (p.getState(), p.getPresets(), "Rotary Speaker", kAccent),
      panelView ("p.rotors", kAccent),
      panelHorn ("p.horn", kAccent),
      panelDrum ("p.drum", kAccent),
      panelAmp ("p.amp", kAccent),
      panelMics ("p.mics", kAccent),
      panelOut ("p.output", kAccent),
      view (p),
      speedSelect (p.getState(), ids::speed, kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      midiChoice (p.getState(), ids::midi, "k.midi")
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
    place (header, 0, 0, 784, 40);
    place (panelView, 8, 48, 364, 226);
    place (view, 16, 70, 348, 156);
    place (speedSelect, 16, 232, 348, 34);
    place (panelHorn, 380, 48, 396, 111);
    place (panelDrum, 380, 163, 396, 111);
    const char* horn[] = { ids::hornSlow, ids::hornFast, ids::hornAccel, ids::hornDecel, ids::hornDoppler, ids::hornDepth };
    const char* drum[] = { ids::drumSlow, ids::drumFast, ids::drumAccel, ids::drumDecel, ids::drumDoppler, ids::drumDepth };
    const char* keys[] = { "k.slow", "k.fast", "k.accel", "k.decel", "k.doppler", "k.depth" };
    for (int i = 0; i < 6; ++i)
    {
        knob (horn[i], keys[i], 386 + i * 64, 68);
        knob (drum[i], keys[i], 386 + i * 64, 183);
    }
    place (panelAmp, 8, 282, 202, 184);
    knob (ids::drive, "k.drive", 14, 306);
    knob (ids::tone, "k.tone", 78, 306);
    knob (ids::crossover, "k.crossover", 142, 306);
    place (midiChoice, 18, 408, 182, 44);
    place (panelMics, 218, 282, 334, 184);
    knob (ids::balance, "k.balance", 228, 306);
    knob (ids::distance, "k.distance", 292, 306);
    knob (ids::angle, "k.angle", 356, 306);
    knob (ids::width, "k.width", 420, 306);
    knob (ids::cabinet, "k.cabinet", 484, 306);
    place (panelOut, 560, 282, 216, 184);
    knob (ids::mix, "k.mix", 566, 306);
    knob (ids::output, "k.output", 630, 306);
    place (meterIn, 700, 306, 34, 148);
    place (meterOut, 738, 306, 34, 148);
    finishSetup();
    startTimerHz (30);
}

void RotaryEditor::timerCallback()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot) { const float v = m.take (slot); return v < -150.0f ? -100.0f : v; };
    meterIn.setValue (0, level (kMeterInL));
    meterIn.setValue (1, level (kMeterInR));
    meterOut.setValue (0, level (kMeterOutL));
    meterOut.setValue (1, level (kMeterOutR));
    view.repaint();
}
} // namespace ofx::rotary
