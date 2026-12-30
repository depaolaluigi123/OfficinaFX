#include "FeedbackEditor.h"

#include "FeedbackIds.h"

#include <ofx/gui/Theme.h>

namespace ofx::feedback
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffe0624f };

    juce::String noteName (double hz)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int midi = (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0));
        return juce::String (names[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1);
    }
}

HoldButton::HoldButton (juce::AudioProcessorValueTreeState& state, juce::Colour accentColour)
    : param (*state.getParameter (ids::hold)), accent (accentColour),
      attachment (param, [this] (float v) { on = v > 0.5f; repaint(); })
{
    attachment.sendInitialUpdate();
    latch = on; // a held session opens latched
}

void HoldButton::paint (juce::Graphics& g)
{
    auto draw = [&] (juce::Rectangle<float> r, const juce::String& words, bool lit)
    {
        g.setColour (lit ? accent.withAlpha (0.85f) : panel.darker (0.2f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (lit ? accent : border);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour (lit ? background : textDim);
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.drawText (words, r, juce::Justification::centred, false);
    };
    const auto all = getLocalBounds().toFloat().reduced (1.0f);
    draw (all.withTrimmedRight (54.0f), ofx::tr ("k.hold"), on);
    draw (latchArea().toFloat().reduced (1.0f), ofx::tr ("k.latch"), latch);
}

void HoldButton::mouseDown (const juce::MouseEvent& e)
{
    if (latchArea().contains (e.getPosition()))
    {
        latch = ! latch;
        attachment.setValueAsCompleteGesture (latch && on ? 1.0f : 0.0f);
    }
    else if (latch)
        attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
    else
    {
        pressed = true;
        attachment.beginGesture();
        attachment.setValueAsPartOfGesture (1.0f);
    }
    repaint();
}

void HoldButton::release()
{
    if (! pressed)
        return;
    pressed = false;
    attachment.setValueAsPartOfGesture (0.0f);
    attachment.endGesture();
}

void GrowthView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101215));
    g.fillRoundedRectangle (b, 5.0f);
    auto r = b.reduced (10.0f, 8.0f);
    auto words = r.removeFromLeft (190.0f);
    const float note = proc.getNoteHz(), howl = proc.getHowlHz(), growth = proc.getGrowth();
    g.setColour (note > 0.0f ? text : textDim);
    g.setFont (juce::Font (34.0f, juce::Font::bold));
    g.drawText (note > 0.0f ? noteName (note) : juce::String ("-"), words.removeFromTop (50.0f), juce::Justification::centred, false);
    g.setFont (juce::Font (11.0f));
    g.setColour (textDim);
    if (note > 0.0f || growth > 0.01f)
    {
        g.drawText (ofx::tr ("t.note") + " " + juce::String (note, 1) + " Hz", words.removeFromTop (18.0f), juce::Justification::centred, false);
        g.drawText (ofx::tr ("t.howl") + " " + juce::String (howl, 1) + " Hz", words.removeFromTop (18.0f), juce::Justification::centred, false);
    }
    else
        g.drawFittedText (ofx::tr ("t.noNote"), words.removeFromTop (36.0f).toNearestInt(), juce::Justification::centred, 2);

    // the loop grows: the envelope is the howl over the last five seconds, the ripple inside it is for the eye only
    juce::Path top, wave;
    const int count = FeedbackProcessor::kHistory;
    auto heightAt = [&] (float t) // 0 = oldest, 1 = now
    {
        return proc.history ((int) std::lround ((1.0f - t) * (float) (count - 1))) * r.getHeight() * 0.45f;
    };
    constexpr int points = 600;
    for (int i = 0; i <= points; ++i)
    {
        const float t = (float) i / (float) points, x = r.getX() + r.getWidth() * t;
        const float a = heightAt (t), y = r.getCentreY() - a * std::sin ((float) i * 0.9f);
        if (i == 0)
        {
            top.startNewSubPath (x, r.getCentreY() - a);
            wave.startNewSubPath (x, y);
        }
        else
        {
            top.lineTo (x, r.getCentreY() - a);
            wave.lineTo (x, y);
        }
    }
    g.setColour (kAccent.withAlpha (0.45f));
    g.strokePath (wave, juce::PathStrokeType (1.0f));
    g.setColour (kAccent);
    g.strokePath (top, juce::PathStrokeType (1.6f));
    g.strokePath (top, juce::PathStrokeType (1.6f), juce::AffineTransform::verticalFlip (2.0f * r.getCentreY()));
}

FeedbackEditor::FeedbackEditor (FeedbackProcessor& p)
    : OfxEditorBase (p, 790, 500),
      proc (p),
      header (p.getState(), p.getPresets(), "Feedback", kAccent),
      panelView ("p.howl", kAccent),
      panelTime ("p.time", kAccent),
      panelPitch ("p.pitch", kAccent),
      panelDirect ("p.direct", kAccent),
      panelOut ("p.output", kAccent),
      view (p),
      engine (p.getState(), ids::engine, "k.engine"),
      harmonic (p.getState(), ids::harmonic, "k.harmonic"),
      range (p.getState(), ids::range, "k.range"),
      hold (p.getState(), kAccent),
      driveOn (p.getState(), ids::driveOn, "k.driveOn", kAccent),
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
    place (header, 0, 0, 790, 40);
    place (panelView, 8, 48, 774, 190);
    place (view, 16, 72, 590, 158);
    place (engine, 620, 66, 150, 46);
    place (harmonic, 620, 116, 150, 46);
    place (range, 620, 166, 150, 46);
    place (hold, 620, 214, 150, 20);
    place (panelTime, 8, 246, 292, 246);
    knob (ids::onset, "k.onset", 24, 272);
    knob (ids::swell, "k.swell", 122, 272);
    knob (ids::decay, "k.decay", 220, 272);
    knob (ids::amount, "k.amount", 72, 380);
    knob (ids::sensitivity, "k.sensitivity", 174, 380);
    place (panelPitch, 308, 246, 170, 246);
    knob (ids::vibRate, "k.vibRate", 320, 272);
    knob (ids::vibDepth, "k.vibDepth", 402, 272);
    knob (ids::fbTone, "k.fbTone", 361, 380);
    place (panelDirect, 486, 246, 170, 246);
    knob (ids::drive, "k.drive", 498, 272);
    knob (ids::tone, "k.tone", 580, 272);
    place (driveOn, 498, 392, 146, 24);
    place (panelOut, 664, 246, 118, 246);
    knob (ids::mix, "k.mix", 662, 272);
    knob (ids::output, "k.output", 720, 272);
    place (meterIn, 676, 376, 40, 106);
    place (meterOut, 730, 376, 40, 106);
    finishSetup();
    timerCallback();
    startTimerHz (30);
}

void FeedbackEditor::timerCallback()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot) { const float v = m.take (slot); return v < -150.0f ? -100.0f : v; };
    meterIn.setValue (0, level (kMeterInL));
    meterIn.setValue (1, level (kMeterInR));
    meterOut.setValue (0, level (kMeterOutL));
    meterOut.setValue (1, level (kMeterOutR));
    view.repaint();
    hold.repaint(); // follows the language
}
} // namespace ofx::feedback
