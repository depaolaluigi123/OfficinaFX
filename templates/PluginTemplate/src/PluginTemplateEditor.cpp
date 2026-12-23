#include "PluginTemplateEditor.h"

#include "PluginTemplateIds.h"

namespace ofx::pluginTemplate
{
using namespace gui::theme;

PluginTemplateEditor::PluginTemplateEditor (PluginTemplateProcessor& p)
    : OfxEditorBase (p, 360, 240),
      proc (p),
      header (p.getState(), p.getPresets(), "Template", copper),
      panel ("panel.main", copper),
      gainKnob (p.getState(), ids::gain, "k.gain", copper),
      modeChoice (p.getState(), ids::mode, "c.mode"),
      meter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    // Everything goes into `content`, in base-size coordinates.
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 360, 40);
    panel.setBounds (8, 48, 344, 184);
    content.addAndMakeVisible (panel);
    content.addAndMakeVisible (gainKnob);
    gainKnob.setBounds (30, 80, 90, 110);
    content.addAndMakeVisible (modeChoice);
    modeChoice.setBounds (140, 96, 100, 34);
    content.addAndMakeVisible (meter);
    meter.setBounds (270, 72, 60, 150);

    finishSetup();
    startTimerHz (30);
}

PluginTemplateEditor::~PluginTemplateEditor()
{
    stopTimer();
}

void PluginTemplateEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::pluginTemplate