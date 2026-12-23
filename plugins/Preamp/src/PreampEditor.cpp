#include "PreampEditor.h"

#include "PreampIds.h"

namespace ofx::preamp
{
namespace
{
    const juce::Colour kAccent { 0xff4fc1b0 }; // teal
}

PreampEditor::PreampEditor (PreampProcessor& p)
    : OfxEditorBase (p, 640, 350),
      proc (p),
      header (p.getState(), p.getPresets(), "Preamp", kAccent),
      panelIn ("p.input", kAccent),
      panelCharacter ("p.character", kAccent),
      panelOut ("p.output", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      inputKnob (p.getState(), ids::input, "k.input", kAccent),
      highPassKnob (p.getState(), ids::highPass, "k.highPass", kAccent),
      colorKnob (p.getState(), ids::color, "k.color", kAccent),
      driftKnob (p.getState(), ids::drift, "k.drift", kAccent),
      outputKnob (p.getState(), ids::output, "k.output", kAccent),
      styleSelect (p.getState(), ids::style, kAccent),
      qualityChoice (p.getState(), ids::quality, "k.quality"),
      matchToggle (p.getState(), ids::matchLevel, "t.match", kAccent)
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 640, 40);
    place (panelIn, 8, 48, 130, 294);
    place (panelCharacter, 146, 48, 348, 294);
    place (panelOut, 502, 48, 130, 294);

    place (meterIn, 16, 76, 40, 258);
    place (inputKnob, 60, 76, 72, 96);
    place (highPassKnob, 60, 190, 72, 96);

    place (styleSelect, 156, 76, 328, 26);
    place (colorKnob, 222, 112, 196, 220);
    place (driftKnob, 156, 240, 70, 94);
    place (qualityChoice, 416, 284, 70, 44);

    place (outputKnob, 508, 76, 72, 96);
    place (matchToggle, 156, 114, 96, 24);
    place (meterOut, 584, 76, 40, 258);

    finishSetup();
    startTimerHz (30);
}

PreampEditor::~PreampEditor()
{
    stopTimer();
}

void PreampEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::preamp
