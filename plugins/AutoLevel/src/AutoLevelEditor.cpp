#include "AutoLevelEditor.h"

#include "AutoLevelIds.h"

#include <ofx/core/Translations.h>

namespace ofx::autolevel
{
using namespace gui::theme;

void FaderView::paint (juce::Graphics& gfx)
{
    auto r = getLocalBounds().toFloat();
    gfx.setColour (panelRaised);
    gfx.fillRoundedRectangle (r, 4.f);
    gfx.setColour (textDim);
    gfx.setFont (11.f);
    gfx.drawText (ofx::tr ("m.fader"), getLocalBounds().removeFromTop (16), juce::Justification::centred);
    auto bar = r.reduced (8.f, 0.f).withTrimmedTop (20.f).withTrimmedBottom (22.f);
    const float lo = juce::jmin (-1.0f, rMin), hi = juce::jmax (1.0f, rMax);
    auto xOf = [&] (float db) { return bar.getX() + bar.getWidth() * (db - lo) / (hi - lo); };
    gfx.setColour (border);
    gfx.fillRect (bar);
    gfx.setColour (copper);
    const float x0 = xOf (0.f), x1 = xOf (juce::jlimit (lo, hi, g));
    gfx.fillRect (juce::Rectangle<float> (juce::jmin (x0, x1), bar.getY(), std::abs (x1 - x0), bar.getHeight()));
    gfx.setColour (text);
    gfx.fillRect (x0 - 0.5f, bar.getY() - 3.f, 1.f, bar.getHeight() + 6.f);
    gfx.setFont (13.f);
    gfx.drawText (juce::String (g, 1) + " dB", getLocalBounds().removeFromBottom (20), juce::Justification::centred);
}

AutoLevelEditor::AutoLevelEditor (AutoLevelProcessor& p)
    : OfxEditorBase (p, 800, 250),
      proc (p),
      header (p.getState(), p.getPresets(), "Auto Level", copper),
      pTarget ("panel.target", copper), pDetect ("panel.detect", sage), pOut ("panel.out", copper),
      kTarget (p.getState(), ids::target, "k.target", copper),
      kMin (p.getState(), ids::rangeMin, "k.rangeMin", copper),
      kMax (p.getState(), ids::rangeMax, "k.rangeMax", copper),
      kSens (p.getState(), ids::sensitivity, "k.sensitivity", sage),
      kMusic (p.getState(), ids::musicSensitivity, "k.musicSensitivity", sage),
      kOut (p.getState(), ids::outGain, "k.outGain", copper),
      cSpeed (p.getState(), ids::speed, "c.speed"),
      cMode (p.getState(), ids::mode, "c.mode"),
      tWrite (p.getState(), ids::write, "t.write", copper),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pTarget, 8, 48, 262, 194);
    place (pDetect, 274, 48, 252, 194);
    place (pOut, 530, 48, 262, 194);
    place (kTarget, 16, 84, 76, 130);
    place (kMin, 96, 84, 76, 130);
    place (kMax, 176, 84, 76, 130);
    place (kSens, 282, 84, 76, 130);
    place (kMusic, 362, 84, 76, 130);
    place (cSpeed, 444, 88, 76, 44);
    place (cMode, 444, 140, 76, 44);
    place (kOut, 538, 84, 76, 130);
    place (fader, 620, 84, 110, 60);
    place (tWrite, 620, 154, 110, 26);
    place (mOut, 738, 84, 46, 150);
    finishSetup();
    startTimerHz (30);
}

AutoLevelEditor::~AutoLevelEditor() { stopTimer(); }

void AutoLevelEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    auto& st = proc.getState();
    fader.setValues (proc.getControlGainDb(), st.getRawParameterValue (ids::rangeMin)->load(),
                     st.getRawParameterValue (ids::rangeMax)->load());
}
} // namespace ofx::autolevel
