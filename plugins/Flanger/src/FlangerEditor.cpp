#include "FlangerEditor.h"

#include "FlangerIds.h"

namespace ofx::flanger
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff4fc1b0 };
}

FlangerEditor::FlangerEditor (FlangerProcessor& p)
    : OfxEditorBase (p, 760, 550),
      proc (p),
      header (p.getState(), p.getPresets(), "Flanger", kAccent),
      comb (p.getState()),
      sweepPanel ("panel.sweep", kAccent),
      feedbackPanel ("panel.feedback", kAccent),
      independentPanel ("panel.independent", copper),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 760, 40);
    content.addAndMakeVisible (comb);
    comb.setBounds (8, 48, 744, 150);

    sweepPanel.setBounds (8, 206, 380, 336);
    feedbackPanel.setBounds (396, 206, 356, 170);
    independentPanel.setBounds (396, 384, 356, 158);
    for (auto* c : { &sweepPanel, &feedbackPanel, &independentPanel })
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

    knob (ids::delay, "k.delay", 16, 232);
    knob (ids::depth, "k.depth", 94, 232);
    knob (ids::rate, "k.rate", 172, 232);
    knob (ids::stereo, "k.stereo", 250, 232);
    knob (ids::mix, "k.mix", 16, 326);
    knob (ids::gain, "k.gain", 94, 326);
    toggle (ids::tapeMode, "t.tape", 176, 334, 120);
    toggle (ids::stop, "t.stop", 176, 360, 120);
    toggle (ids::invertMix, "t.invertMix", 176, 386, 120);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (304, 326, 34, 90);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (344, 326, 34, 90);
    choice (ids::waveform, "c.waveform", 16, 430, 130);
    choice (ids::sync, "c.sync", 156, 430, 130);

    knob (ids::feedback, "k.feedback", 404, 232);
    knob (ids::filterFreq, "k.filterFreq", 484, 232);
    toggle (ids::filterOn, "t.filterOn", 574, 240, 100);
    choice (ids::filterType, "c.filterType", 574, 270, 120);

    toggle (ids::independentLR, "t.independent", 404, 412, 160, copper);
    knob (ids::rateR, "k.rateR", 404, 442, copper);
    knob (ids::depthR, "k.depthR", 484, 442, copper);
    knob (ids::feedbackR, "k.feedbackR", 564, 442, copper);

    finishSetup();
    refreshFromMeters();
    startTimerHz (30);
}

FlangerEditor::~FlangerEditor()
{
    stopTimer();
}

void FlangerEditor::refreshFromMeters()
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
    comb.repaint();
}
} // namespace ofx::flanger