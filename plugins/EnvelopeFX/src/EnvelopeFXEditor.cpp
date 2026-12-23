#include "EnvelopeFXEditor.h"

#include "EnvelopeFXIds.h"

namespace ofx::envelopefx
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffe2a23b };
}

EnvelopeFXEditor::EnvelopeFXEditor (EnvelopeFXProcessor& p)
    : OfxEditorBase (p, 800, 566),
      proc (p),
      header (p.getState(), p.getPresets(), "EnvelopeFX", kAccent),
      envView (p, kAccent),
      shapePanel ("panel.shape", kAccent),
      detectorPanel ("panel.detector", kAccent),
      sweepPanel ("panel.sweeps", kAccent),
      delayPanel ("panel.delay", sage),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);
    shapePanel.setBounds (8, 48, 784, 170);
    detectorPanel.setBounds (8, 226, 236, 160);
    sweepPanel.setBounds (252, 226, 540, 160);
    delayPanel.setBounds (8, 394, 784, 164);
    for (auto* c : { &shapePanel, &detectorPanel, &sweepPanel, &delayPanel })
        content.addAndMakeVisible (*c);
    content.addAndMakeVisible (envView);
    envView.setBounds (16, 76, 768, 134);

    auto add = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c = kAccent)
    { add (std::make_unique<OfxKnob> (st, id, key, c), x, y, 74, 88); };

    knob (ids::envLength, "k.envLength", 16, 254);
    knob (ids::sensitivity, "k.sensitivity", 98, 254);
    add (std::make_unique<OfxChoice> (st, ids::sync, "c.sync"), 16, 346, 140, 34);

    const int sx[6] = { 262, 348, 434, 520, 606, 692 };
    knob (ids::volumeRange, "k.volumeRange", sx[0], 254);
    knob (ids::lowCutRange, "k.lowCutRange", sx[1], 254);
    knob (ids::lowCutRes, "k.lowCutRes", sx[2], 254);
    knob (ids::highCutRange, "k.highCutRange", sx[3], 254);
    knob (ids::highCutRes, "k.highCutRes", sx[4], 254);
    knob (ids::glitchRange, "k.glitchRange", sx[5], 254, copper);

    const char* dIds[9] = { ids::delayRange, ids::delayTimeFactor, ids::delayFeedback, ids::delayLowCut, ids::delayLowRes,
                            ids::delayHighCut, ids::delayHighRes, ids::mix, nullptr };
    const char* dKeys[9] = { "k.delayRange", "k.delayTimeFactor", "k.delayFeedback", "k.delayLowCut", "k.delayLowRes",
                             "k.delayHighCut", "k.delayHighRes", "k.mix", nullptr };
    for (int k = 0; k < 8; ++k)
        knob (dIds[k], dKeys[k], 16 + 80 * k, 428, k == 7 ? kAccent : sage);

    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (740, 428, 34, 88);

    finishSetup();
    refreshFromMeters();
    startTimerHz (30);
}

EnvelopeFXEditor::~EnvelopeFXEditor()
{
    stopTimer();
}

void EnvelopeFXEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
    envView.repaint();
}
} // namespace ofx::envelopefx
