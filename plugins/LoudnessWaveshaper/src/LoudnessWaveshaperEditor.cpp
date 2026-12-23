#include "LoudnessWaveshaperEditor.h"

#include "LoudnessWaveshaperIds.h"
#include "LoudnessWaveshaperCurve.h"

namespace ofx::loudnesswaveshaper
{
using namespace gui::theme;

void CurveView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.f);
    g.setColour (panelRaised);
    g.fillRoundedRectangle (r, 4.f);
    g.setColour (border);
    g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY());
    g.drawLine (r.getCentreX(), r.getY(), r.getCentreX(), r.getBottom());
    g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getY()); // identity
    auto& st = proc.getState();
    const bool on = st.getRawParameterValue (ids::inOn)->load() > 0.5f;
    const double e = on ? 0.01 * st.getRawParameterValue (ids::effect)->load() : 0.0;
    const double k = st.getRawParameterValue (ids::curve)->load() / 50.0;
    const double gain = std::pow (10.0, (on ? st.getRawParameterValue (ids::inGain)->load() : 0.0f) / 20.0);
    juce::Path path;
    for (int i = 0; i <= 80; ++i)
    {
        const double x = -1.0 + 2.0 * i / 80.0;
        const double y = std::clamp (shaperTransfer (std::clamp (x * gain, -1.5, 1.5), e, k), -1.0, 1.0);
        const float px = r.getX() + (float) (0.5 * (x + 1.0)) * r.getWidth();
        const float py = r.getBottom() - (float) (0.5 * (y + 1.0)) * r.getHeight();
        i == 0 ? path.startNewSubPath (px, py) : path.lineTo (px, py);
    }
    g.setColour (copper);
    g.strokePath (path, juce::PathStrokeType (2.f));
}

LoudnessWaveshaperEditor::LoudnessWaveshaperEditor (LoudnessWaveshaperProcessor& p)
    : OfxEditorBase (p, 700, 250),
      proc (p),
      header (p.getState(), p.getPresets(), "Loudness Waveshaper", copper),
      pShaper ("panel.shaper", copper), pOut ("panel.out", copper), pMeters ("panel.meters", copper),
      kIn (p.getState(), ids::inGain, "k.inGain", copper),
      kEffect (p.getState(), ids::effect, "k.effect", copper),
      kCurve (p.getState(), ids::curve, "k.curve", copper),
      kOut (p.getState(), ids::outGain, "k.outGain", copper),
      tSplit (p.getState(), ids::bandSplit, "t.bandSplit", sage),
      tClip (p.getState(), ids::clip0dB, "t.clip0dB", sage),
      tOn (p.getState(), ids::inOn, "t.inOn", sage),
      curveView (p),
      mIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 700, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pShaper, 8, 48, 380, 194);
    place (pOut, 392, 48, 190, 194);
    place (pMeters, 586, 48, 106, 194);
    place (kIn, 16, 84, 76, 130);
    place (kEffect, 96, 84, 76, 130);
    place (kCurve, 176, 84, 76, 130);
    place (curveView, 262, 84, 120, 120);
    place (kOut, 400, 84, 76, 130);
    place (tOn, 484, 90, 94, 26);
    place (tSplit, 484, 130, 94, 26);
    place (tClip, 484, 170, 94, 26);
    place (mIn, 596, 84, 40, 150);
    place (mOut, 642, 84, 40, 150);
    finishSetup();
    startTimerHz (30);
}

LoudnessWaveshaperEditor::~LoudnessWaveshaperEditor() { stopTimer(); }

void LoudnessWaveshaperEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    mIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    curveView.repaint();
}
} // namespace ofx::loudnesswaveshaper
