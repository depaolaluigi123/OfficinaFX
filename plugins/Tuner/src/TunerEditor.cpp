#include "TunerEditor.h"

#include "TunerIds.h"

#include <cmath>

namespace ofx::tuner
{
namespace
{
    const juce::Colour kAccent { 0xff6fbf73 }; // green
    constexpr float kInTuneCents = 3.0f;
    constexpr float kRange = 50.0f;
} // namespace

TunerDisplay::TunerDisplay (TunerProcessor& p, juce::Colour a) : proc (p), accent (a)
{
    setOpaque (false);
    reading = proc.getReading();
    tuning = juce::roundToInt (proc.getState().getRawParameterValue (ids::tuning)->load());
    transpose = juce::roundToInt (proc.getState().getRawParameterValue (ids::transpose)->load());
    needle = reading.active ? (float) juce::jlimit (-60.0, 60.0, reading.cents) : 0.0f;
    fade = reading.active ? 1.0f : 0.0f;
    startTimerHz (30);
}

TunerDisplay::~TunerDisplay()
{
    stopTimer();
}

void TunerDisplay::timerCallback()
{
    const auto r = proc.getReading();
    const int tu = juce::roundToInt (proc.getState().getRawParameterValue (ids::tuning)->load());
    const int tr = juce::roundToInt (proc.getState().getRawParameterValue (ids::transpose)->load());
    const float target = r.active ? (float) juce::jlimit (-60.0, 60.0, r.cents) : 0.0f;
    const float newNeedle = needle + 0.45f * (target - needle);
    const float newFade = fade + (r.active ? 0.35f : -0.2f) * ((r.active ? 1.0f : 0.0f) - fade);
    const bool same = r.active == reading.active && r.midiNote == reading.midiNote && r.stringIndex == reading.stringIndex
                      && std::abs (r.hz - reading.hz) < 0.005 && std::abs (r.cents - reading.cents) < 0.05
                      && tu == tuning && tr == transpose && std::abs (newNeedle - needle) < 0.02f
                      && std::abs (newFade - fade) < 0.01f;
    reading = r;
    tuning = tu;
    transpose = tr;
    needle = newNeedle;
    fade = newFade;
    if (! same)
        repaint();
}

void TunerDisplay::paint (juce::Graphics& g)
{
    using namespace gui::theme;
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    const int w = getWidth();
    const bool on = reading.active;
    const float cents = on ? (float) reading.cents : 0.0f;
    const bool inTune = on && std::abs (cents) <= kInTuneCents;
    const juce::Colour hot = inTune ? accent : juce::Colour (0xffe6e8eb);

    // note name and octave
    {
        const juce::String name = on ? noteName (reading.midiNote, false) : juce::String ("--");
        const juce::String oct = on ? juce::String (reading.midiNote / 12 - 1) : juce::String();
        juce::Font big (68.0f, juce::Font::bold), small (30.0f, juce::Font::bold);
        const float wName = big.getStringWidthFloat (name), wOct = small.getStringWidthFloat (oct);
        const float total = wName + (oct.isEmpty() ? 0.0f : wOct + 2.0f);
        const float x0 = ((float) w - total) * 0.5f;
        g.setColour (on ? hot : textDim.withAlpha (0.6f));
        g.setFont (big);
        g.drawText (name, juce::Rectangle<float> (x0, 2.0f, wName + 2.0f, 74.0f), juce::Justification::centredLeft, false);
        if (oct.isNotEmpty())
        {
            g.setFont (small);
            g.drawText (oct, juce::Rectangle<float> (x0 + wName + 2.0f, 40.0f, wOct + 4.0f, 34.0f), juce::Justification::centredLeft, false);
        }
    }

    // frequency and cents, or the hint
    {
        g.setFont (juce::Font (14.0f));
        g.setColour (inTune ? accent : textDim);
        juce::String line;
        if (on)
            line = (inTune ? ofx::tr ("tuner.inTune") + "     " : juce::String()) + juce::String (reading.hz, 1) + " Hz     " + (cents >= 0.0f ? "+" : "") + juce::String (juce::roundToInt (cents)) + " ct";
        else
            line = ofx::tr ("tuner.play");
        g.drawText (line, 0, 76, w, 18, juce::Justification::centred, false);
    }

    // arrows
    {
        const bool low = on && cents < -kInTuneCents, high = on && cents > kInTuneCents;
        auto arrow = [&] (bool left, bool lit, const juce::String& text)
        {
            const float cx = left ? 70.0f : (float) w - 70.0f;
            const juce::Colour c = lit ? juce::Colour (0xffd9b44a) : textDim.withAlpha (0.35f);
            juce::Path p;
            const float dir = left ? -1.0f : 1.0f;
            p.addTriangle (cx + dir * 22.0f, 38.0f, cx - dir * 10.0f, 24.0f, cx - dir * 10.0f, 52.0f);
            g.setColour (c);
            g.fillPath (p);
            g.setFont (juce::Font (12.0f, juce::Font::bold));
            g.drawText (text, (int) cx - 60, 58, 120, 16, juce::Justification::centred, false);
        };
        arrow (true, low, ofx::tr ("tuner.tooLow"));
        arrow (false, high, ofx::tr ("tuner.tooHigh"));
    }

    // cents scale
    {
        const float x0 = 24.0f, x1 = (float) w - 24.0f, y0 = 100.0f, h = 14.0f;
        auto xOf = [&] (float c) { return x0 + (c + kRange) / (2.0f * kRange) * (x1 - x0); };
        g.setColour (panelRaised);
        g.fillRoundedRectangle (x0, y0, x1 - x0, h, 3.0f);
        g.setColour (accent.withAlpha (0.35f));
        g.fillRect (xOf (-kInTuneCents), y0, xOf (kInTuneCents) - xOf (-kInTuneCents), h);
        g.setColour (textDim);
        for (int c = -50; c <= 50; c += 10)
        {
            const float x = xOf ((float) c);
            const float len = c == 0 ? 20.0f : (c % 50 == 0 ? 16.0f : 11.0f);
            g.drawLine (x, y0 + h, x, y0 + h + len - 8.0f, c == 0 ? 2.0f : 1.0f);
        }
        g.setFont (juce::Font (11.0f));
        g.drawText ("-50", (int) xOf (-50.0f) - 20, (int) (y0 + h + 12.0f), 40, 12, juce::Justification::centred, false);
        g.drawText ("0", (int) xOf (0.0f) - 20, (int) (y0 + h + 12.0f), 40, 12, juce::Justification::centred, false);
        g.drawText ("+50", (int) xOf (50.0f) - 20, (int) (y0 + h + 12.0f), 40, 12, juce::Justification::centred, false);

        if (fade > 0.02f)
        {
            const float nx = xOf (juce::jlimit (-kRange, kRange, needle));
            const bool pinned = std::abs (needle) > kRange;
            const juce::Colour nc = (inTune ? accent : (pinned ? juce::Colour (meterHigh) : juce::Colour (0xffe6e8eb))).withAlpha (juce::jlimit (0.0f, 1.0f, fade));
            g.setColour (nc);
            g.fillRoundedRectangle (nx - 2.0f, y0 - 4.0f, 4.0f, h + 8.0f, 2.0f);
            juce::Path tri;
            tri.addTriangle (nx - 6.0f, y0 - 10.0f, nx + 6.0f, y0 - 10.0f, nx, y0 - 3.0f);
            g.fillPath (tri);
        }
    }

    // string chips
    {
        const auto& info = getTuning (tuning);
        if (info.count > 0)
        {
            const float cw = 56.0f, gap = 8.0f, ch = 24.0f;
            const float total = info.count * cw + (info.count - 1) * gap;
            float x = ((float) w - total) * 0.5f;
            const float y = (float) getHeight() - ch - 8.0f;
            for (int i = 0; i < info.count; ++i, x += cw + gap)
            {
                const bool lit = on && reading.stringIndex == i;
                const auto r = juce::Rectangle<float> (x, y, cw, ch);
                g.setColour (lit ? (inTune ? accent : juce::Colour (0xffd9b44a)) : panelRaised);
                g.fillRoundedRectangle (r, 5.0f);
                g.setColour (lit ? juce::Colours::transparentBlack : border);
                g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
                g.setColour (lit ? juce::Colour (0xff17191d) : textDim);
                g.setFont (juce::Font (13.0f, juce::Font::bold));
                g.drawText (noteName (info.notes[i] + transpose, true), r.toNearestInt(), juce::Justification::centred, false);
            }
        }
    }
}

TunerEditor::TunerEditor (TunerProcessor& p)
    : OfxEditorBase (p, 560, 340),
      proc (p),
      header (p.getState(), p.getPresets(), "Tuner", kAccent),
      panelSettings ("p.settings", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      display (p, kAccent),
      referenceKnob (p.getState(), ids::reference, "k.reference", kAccent),
      transposeKnob (p.getState(), ids::transpose, "k.transpose", kAccent),
      tuningChoice (p.getState(), ids::tuning, "k.tuning"),
      muteToggle (p.getState(), ids::mute, "t.mute", kAccent),
      meterTimer ([this]
                  {
                      auto& m = proc.getMeters();
                      meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
                      meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
                      meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
                      meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
                  })
{
    referenceKnob.setDoubleClickValue (440.0);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 560, 40);
    place (meterIn, 8, 48, 34, 284);
    place (display, 48, 48, 464, 166);
    place (panelSettings, 48, 220, 464, 112);
    place (referenceKnob, 62, 242, 76, 86);
    place (transposeKnob, 152, 242, 76, 86);
    place (tuningChoice, 254, 262, 138, 44);
    place (muteToggle, 410, 270, 90, 28);
    place (meterOut, 518, 48, 34, 284);

    finishSetup();
}

TunerEditor::~TunerEditor() = default;
} // namespace ofx::tuner
