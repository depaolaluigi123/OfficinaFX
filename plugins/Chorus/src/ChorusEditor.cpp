#include "ChorusEditor.h"

#include "ChorusIds.h"

namespace ofx::chorus
{
namespace
{
    const juce::Colour kAccent { 0xff7fa8d9 };
}

ChorusEditor::ChorusEditor (ChorusProcessor& p)
    : OfxEditorBase (p, 624, 330),
      proc (p),
      header (p.getState(), p.getPresets(), "Chorus", kAccent),
      panelView ("p.voices", kAccent),
      panelMeters ({}, kAccent),
      panelMod ("p.modulation", kAccent),
      panelStereo ("p.stereoTone", kAccent),
      panelOut ("p.output", kAccent),
      view (p),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      modeSelect (p.getState(), ids::mode, kAccent),
      rateKnob (p.getState(), ids::rate, "k.rate", kAccent),
      depthKnob (p.getState(), ids::depth, "k.depth", kAccent),
      delayKnob (p.getState(), ids::delay, "k.delay", kAccent),
      voicesKnob (p.getState(), ids::voices, "k.voices", kAccent),
      widthKnob (p.getState(), ids::width, "k.width", kAccent),
      lowCutKnob (p.getState(), ids::lowCut, "k.lowCut", kAccent),
      toneKnob (p.getState(), ids::tone, "k.tone", kAccent),
      mixKnob (p.getState(), ids::mix, "k.mix", kAccent),
      gainKnob (p.getState(), ids::outGain, "k.outGain", kAccent)
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 624, 40);
    place (panelView, 8, 48, 500, 118);
    place (view, 16, 72, 484, 86);
    place (panelMeters, 516, 48, 100, 118);
    place (meterIn, 530, 58, 34, 98);
    place (meterOut, 570, 58, 34, 98);

    place (panelMod, 8, 174, 260, 148);
    place (modeSelect, 16, 198, 244, 22);
    place (rateKnob, 14, 226, 62, 88);
    place (depthKnob, 76, 226, 62, 88);
    place (delayKnob, 138, 226, 62, 88);
    place (voicesKnob, 200, 226, 62, 88);

    place (panelStereo, 274, 174, 198, 148);
    place (widthKnob, 280, 226, 62, 88);
    place (lowCutKnob, 342, 226, 62, 88);
    place (toneKnob, 404, 226, 62, 88);

    place (panelOut, 478, 174, 138, 148);
    place (mixKnob, 484, 226, 62, 88);
    place (gainKnob, 546, 226, 62, 88);

    finishSetup();
    timerCallback();
    startTimerHz (30);
}

ChorusEditor::~ChorusEditor()
{
    stopTimer();
}

void ChorusEditor::timerCallback()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    meterIn.setValue (0, level (kMeterInL));
    meterIn.setValue (1, level (kMeterInR));
    meterOut.setValue (0, level (kMeterOutL));
    meterOut.setValue (1, level (kMeterOutR));

    const bool chorusMode = modeSelect.getIndex() == kChorus;
    if (voicesKnob.isEnabled() != chorusMode)
        voicesKnob.setEnabled (chorusMode);
    view.repaint();
}
} // namespace ofx::chorus
