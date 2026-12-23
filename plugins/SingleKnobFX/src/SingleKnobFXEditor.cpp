#include "SingleKnobFXEditor.h"

#include "SingleKnobFXIds.h"

namespace ofx::singleknobfx
{
using namespace gui::theme;

SingleKnobFXEditor::SingleKnobFXEditor (SingleKnobFXProcessor& p)
    : OfxEditorBase (p, 640, 300),
      proc (p),
      header (p.getState(), p.getPresets(), "Single Knob FX", copper),
      panel ("panel.main", copper),
      typeChoice (p.getState(), ids::type, "c.type"),
      rateChoice (p.getState(), ids::rate, "c.rate"),
      mainKnob (p.getState(), ids::knob, "k.knob", copper),
      resKnob (p.getState(), ids::resonance, "k.resonance", copper),
      inKnob (p.getState(), ids::input, "k.input", copper),
      offKnob (p.getState(), ids::offset, "k.offset", copper),
      meter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 640, 40);
    panel.setBounds (8, 48, 624, 244);
    content.addAndMakeVisible (panel);
    content.addAndMakeVisible (typeChoice);
    typeChoice.setBounds (22, 80, 120, 40);
    for (auto* k : { &resKnob, &inKnob, &offKnob })
    {
        content.addAndMakeVisible (*k);
        k->setBounds (30, 134, 90, 100);
    }
    content.addAndMakeVisible (rateChoice);
    rateChoice.setBounds (22, 240, 120, 40);
    content.addAndMakeVisible (mainKnob);
    mainKnob.setBounds (250, 74, 180, 206);
    content.addAndMakeVisible (meter);
    meter.setBounds (520, 80, 66, 190);

    updateVisibility();
    finishSetup();
    startTimerHz (30);
}

SingleKnobFXEditor::~SingleKnobFXEditor() { stopTimer(); }

void SingleKnobFXEditor::updateVisibility()
{
    const int t = (int) proc.getState().getRawParameterValue (ids::type)->load();
    if (t == shownType)
        return;
    shownType = t;
    resKnob.setVisible (t == kFilterSweep);
    inKnob.setVisible (t == kAutoCompressor);
    offKnob.setVisible (t == kTempoDucking);
    rateChoice.setVisible (t == kTempoDucking);
}

void SingleKnobFXEditor::timerCallback()
{
    updateVisibility();
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::singleknobfx
