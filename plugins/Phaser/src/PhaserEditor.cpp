#include "PhaserEditor.h"

#include "PhaserIds.h"

namespace ofx::phaser
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffd96a8a };
}

PhaserEditor::PhaserEditor (PhaserProcessor& p)
    : OfxEditorBase (p, 800, 560),
      proc (p),
      header (p.getState(), p.getPresets(), "Phaser", kAccent),
      view (p.getState()),
      sweepPanel ("panel.sweep", kAccent),
      feedbackPanel ("panel.feedback", copper),
      outputPanel ("panel.output", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);
    content.addAndMakeVisible (view);
    view.setBounds (8, 48, 784, 150);

    sweepPanel.setBounds (8, 206, 400, 346);
    feedbackPanel.setBounds (416, 206, 376, 230);
    outputPanel.setBounds (416, 444, 376, 108);
    for (auto* c : { &sweepPanel, &feedbackPanel, &outputPanel })
        content.addAndMakeVisible (*c);

    auto add = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c = kAccent)
    {
        add (std::make_unique<OfxKnob> (st, id, key, c), x, y, 74, 88);
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w, juce::Colour c = kAccent)
    {
        add (std::make_unique<OfxToggle> (st, id, key, c), x, y, w, 20);
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        add (std::make_unique<OfxChoice> (st, id, key), x, y, w, 34);
    };

    // the switch in the title row of the panel chooses which of the two controls shows in the first place
    add (std::make_unique<TwoWaySwitch> (st, ids::structure, kAccent), 208, 210, 192, 20);
    knob (ids::notches, "k.notches", 16, 232);
    notchesControl = controls.back().get();
    choice (ids::stages, "c.stages", 16, 250, 74);
    stagesControl = controls.back().get();
    knob (ids::minFreq, "k.minFreq", 94, 232);
    knob (ids::maxFreq, "k.maxFreq", 172, 232);
    knob (ids::rate, "k.rate", 250, 232);
    knob (ids::depth, "k.depth", 328, 232);
    knob (ids::stereo, "k.stereo", 16, 326);
    knob (ids::preDelay, "k.preDelay", 94, 326);
    knob (ids::mix, "k.mix", 172, 326);
    knob (ids::gain, "k.gain", 250, 326);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (338, 326, 26, 90);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (370, 326, 26, 90);
    choice (ids::waveform, "c.waveform", 16, 440, 130);
    choice (ids::sync, "c.sync", 156, 440, 130);
    toggle (ids::pause, "t.pause", 296, 448, 104);

    knob (ids::feedback, "k.feedback", 424, 232, copper);
    knob (ids::fbDelay, "k.fbDelay", 502, 232, copper);
    knob (ids::fbDecay, "k.fbDecay", 580, 232, copper);
    knob (ids::fbDensity, "k.fbDensity", 658, 232, copper);
    knob (ids::fbLowCut, "k.fbLowCut", 424, 326, copper);
    knob (ids::fbHighCut, "k.fbHighCut", 502, 326, copper);
    toggle (ids::invFeedback, "t.invFeedback", 590, 350, 190, copper);

    choice (ids::wetMode, "c.wetMode", 424, 476, 150);

    finishSetup();
    refreshFromMeters();
    startTimerHz (30);
}

PhaserEditor::~PhaserEditor()
{
    stopTimer();
}

void PhaserEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    inMeter.setValue (0, level (kMeterInL));
    inMeter.setValue (1, level (kMeterInR));
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
    const bool classic = (int) std::lround (proc.getState().getRawParameterValue (ids::structure)->load()) == kByStages;
    notchesControl->setVisible (! classic);
    stagesControl->setVisible (classic);
    view.repaint();
}
} // namespace ofx::phaser
