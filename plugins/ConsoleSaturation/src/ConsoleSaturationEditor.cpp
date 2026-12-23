#include "ConsoleSaturationEditor.h"

#include "ConsoleSaturationIds.h"

namespace ofx::consolesaturation
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff6fa3d6 };
}

ConsoleSaturationEditor::ConsoleSaturationEditor (ConsoleSaturationProcessor& p)
    : OfxEditorBase (p, 780, 340),
      proc (p),
      header (p.getState(), p.getPresets(), "Console Saturation", kAccent),
      modelPanel ("panel.model", kAccent),
      drivePanel ("panel.drive", kAccent),
      tonePanel ("panel.tone", kAccent),
      stereoPanel ("panel.stereo", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      driveMeter (OfxMeter::Kind::Level, 1, "m.drive")
{
    const auto accent = kAccent;
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 780, 40);
    modelPanel.setBounds (8, 48, 170, 130);
    drivePanel.setBounds (186, 48, 374, 130);
    tonePanel.setBounds (8, 186, 380, 146);
    stereoPanel.setBounds (396, 186, 376, 146);
    for (auto* c : { &modelPanel, &drivePanel, &tonePanel, &stereoPanel })
        content.addAndMakeVisible (*c);

    auto addTo = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
    };
    auto knob = [&] (const juce::String& id, const char* key, int x, int y, int w = 76, int h = 104)
    {
        addTo (std::make_unique<OfxKnob> (st, id, key, accent), x, y, w, h);
    };
    auto choice = [&] (const juce::String& id, const char* key, int x, int y, int w)
    {
        addTo (std::make_unique<OfxChoice> (st, id, key), x, y, w, 34);
    };

    choice (ids::model, "c.model", 16, 76, 154);
    choice (ids::style, "c.style", 16, 126, 154);
    knob (ids::drive, "k.drive", 196, 72, 84);
    knob (ids::inputTrim, "k.inputTrim", 286, 72, 84);
    knob (ids::outputTrim, "k.outputTrim", 376, 72, 84);
    knob (ids::mix, "k.mix", 466, 72, 84);
    const char* toneIds[] = { ids::highPass, ids::bassLift, ids::toneLow, ids::toneHigh };
    const char* toneKeys[] = { "k.highPass", "k.bassLift", "k.toneLow", "k.toneHigh" };
    for (int k = 0; k < 4; ++k)
        knob (toneIds[k], toneKeys[k], 16 + k * 92, 212, 88);
    const char* stIds[] = { ids::noise, ids::crosstalk, ids::variation, ids::spread };
    const char* stKeys[] = { "k.noise", "k.crosstalk", "k.variation", "k.spread" };
    for (int k = 0; k < 4; ++k)
        knob (stIds[k], stKeys[k], 404 + k * 90, 212, 86);

    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (592, 52, 48, 126);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (646, 52, 48, 126);
    content.addAndMakeVisible (driveMeter);
    driveMeter.setBounds (700, 52, 48, 126);

    finishSetup();
    startTimerHz (30);
}

ConsoleSaturationEditor::~ConsoleSaturationEditor()
{
    stopTimer();
}

void ConsoleSaturationEditor::timerCallback()
{
    auto& m = proc.getMeters();
    inMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    inMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    outMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    outMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    driveMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterDrive)));
}
} // namespace ofx::consolesaturation
