#include "DriveEditor.h"

#include "DriveIds.h"

namespace ofx::drive
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffd9644a };
}

DriveEditor::DriveEditor (DriveProcessor& p)
    : OfxEditorBase (p, 780, 330),
      proc (p),
      header (p.getState(), p.getPresets(), "Drive", kAccent),
      shapePanel ("panel.shape", kAccent),
      bandsPanel ("panel.bands", kAccent),
      outputPanel ("panel.output", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      bandMeter (OfxMeter::Kind::Level, 4, "m.bands")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 780, 40);
    shapePanel.setBounds (8, 48, 190, 274);
    bandsPanel.setBounds (206, 48, 336, 274);
    outputPanel.setBounds (550, 48, 222, 274);
    for (auto* c : { &shapePanel, &bandsPanel, &outputPanel })
        content.addAndMakeVisible (*c);

    auto addTo = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
    };
    auto knob = [&] (const juce::String& id, const char* key, int x, int y, int w = 76, int h = 96)
    {
        addTo (std::make_unique<OfxKnob> (st, id, key, kAccent), x, y, w, h);
    };
    auto choice = [&] (const juce::String& id, const char* key, int x, int y, int w)
    {
        addTo (std::make_unique<OfxChoice> (st, id, key), x, y, w, 34);
    };

    choice (ids::shape, "c.shape", 16, 76, 172);
    choice (ids::bands, "c.bands", 16, 122, 172);
    knob (ids::harmonics, "k.harmonics", 16, 172, 86);
    knob (ids::tone, "k.tone", 106, 172, 80);
    for (int k = 0; k < kMaxBands; ++k)
    {
        const int x = 214 + k * 82;
        knob (ids::driveK (k + 1), ("k.drive" + std::to_string (k + 1)).c_str(), x, 72, 78, 94);
        knob (ids::postK (k + 1), ("k.post" + std::to_string (k + 1)).c_str(), x, 164, 78, 94);
    }
    for (int k = 0; k < 3; ++k)
        knob (ids::crossover (k + 1), ("k.crossover" + std::to_string (k + 1)).c_str(), 254 + k * 82, 262, 62, 56);
    knob (ids::mix, "k.mix", 560, 74, 86);
    knob (ids::outGain, "k.outGain", 660, 74, 100);
    addTo (std::make_unique<OfxToggle> (st, ids::autoGain, "t.autoGain", kAccent), 562, 186, 120, 20);

    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (560, 212, 40, 104);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (604, 212, 40, 104);
    content.addAndMakeVisible (bandMeter);
    bandMeter.setBounds (652, 212, 112, 104);

    finishSetup();
    startTimerHz (30);
}

DriveEditor::~DriveEditor()
{
    stopTimer();
}

void DriveEditor::timerCallback()
{
    auto& m = proc.getMeters();
    inMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    inMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    outMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    outMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    for (int k = 0; k < kMaxBands; ++k)
        bandMeter.setValue (k, juce::jmax (-100.0f, m.take (kMeterBand1 + k)));
}
} // namespace ofx::drive
