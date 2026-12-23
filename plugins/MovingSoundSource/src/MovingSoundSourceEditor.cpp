#include "MovingSoundSourceEditor.h"

#include "MovingSoundSourceIds.h"

namespace ofx::movingsoundsource
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff6fa8dc };
}

MovingSoundSourceEditor::MovingSoundSourceEditor (MovingSoundSourceProcessor& p)
    : OfxEditorBase (p, 800, 600),
      proc (p),
      header (p.getState(), p.getPresets(), "Moving Sound Source", kAccent),
      pathView (p, kAccent),
      pathPanel ("panel.path", kAccent),
      cuesPanel ("panel.cues", kAccent),
      motionPanel ("panel.motion", kAccent),
      triggerPanel ("panel.trigger", copper),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);
    pathPanel.setBounds (8, 48, 392, 392);
    triggerPanel.setBounds (8, 448, 392, 144);
    cuesPanel.setBounds (408, 48, 384, 222);
    motionPanel.setBounds (408, 278, 384, 314);
    for (auto* c : { &pathPanel, &triggerPanel, &cuesPanel, &motionPanel })
        content.addAndMakeVisible (*c);
    content.addAndMakeVisible (pathView);
    pathView.setBounds (16, 78, 376, 354);

    auto add = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c = kAccent)
    { add (std::make_unique<OfxKnob> (st, id, key, c), x, y, 74, 88); };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    { add (std::make_unique<OfxChoice> (st, id, key), x, y, w, 34); };

    const int cx[4] = { 424, 516, 608, 700 };
    knob (ids::gainAmt, "k.gainAmt", cx[0], 78);
    knob (ids::panAmt, "k.panAmt", cx[1], 78);
    knob (ids::pitchAmt, "k.pitchAmt", cx[2], 78);
    knob (ids::airDampAmt, "k.airDampAmt", cx[3], 78);
    knob (ids::reverbAmt, "k.reverbAmt", cx[0], 172);
    knob (ids::reverbTime, "k.reverbTime", cx[1], 172);
    knob (ids::reverbBright, "k.reverbBright", cx[2], 172);
    knob (ids::outGain, "k.outGain", cx[3], 172);

    knob (ids::trackTime, "k.trackTime", cx[0], 308);
    knob (ids::centerTime, "k.centerTime", cx[1], 308);
    knob (ids::bend, "k.bend", cx[2], 308);
    knob (ids::scale, "k.scale", cx[3], 308);
    knob (ids::startX, "k.startX", cx[0], 402);
    knob (ids::startY, "k.startY", cx[1], 402);
    knob (ids::endX, "k.endX", cx[2], 402);
    knob (ids::endY, "k.endY", cx[3], 402);
    knob (ids::trigThreshold, "k.trigThreshold", cx[0], 496, copper);

    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (740, 496, 34, 88);

    choice (ids::trigger, "c.trigger", 16, 478, 120);
    choice (ids::direction, "c.direction", 146, 478, 120);
    choice (ids::sync, "c.sync", 276, 478, 116);
    add (std::make_unique<OfxToggle> (st, ids::manualPad, "t.manualPad", copper), 16, 530, 160, 20);

    finishSetup();
    refreshFromMeters();
    startTimerHz (30);
}

MovingSoundSourceEditor::~MovingSoundSourceEditor()
{
    stopTimer();
}

void MovingSoundSourceEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
    pathView.repaint();
}
} // namespace ofx::movingsoundsource
