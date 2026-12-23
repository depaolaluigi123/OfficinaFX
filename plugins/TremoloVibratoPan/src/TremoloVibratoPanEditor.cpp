#include "TremoloVibratoPanEditor.h"

#include "TremoloVibratoPanIds.h"

namespace ofx::tremolovibratopan
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffd9b44a };
}

TremoloVibratoPanEditor::TremoloVibratoPanEditor (TremoloVibratoPanProcessor& p)
    : OfxEditorBase (p, 720, 540),
      proc (p),
      header (p.getState(), p.getPresets(), "Tremolo Vibrato Pan", kAccent),
      view (p.getState()),
      lfoPanel ("panel.lfo", kAccent),
      amPanel ("panel.am", kAccent),
      fmPanel ("panel.fm", copper),
      panPanel ("panel.pan", juce::Colour (0xff8fd0a0)),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 720, 40);
    content.addAndMakeVisible (view);
    view.setBounds (8, 48, 704, 140);

    lfoPanel.setBounds (8, 196, 704, 126);
    amPanel.setBounds (8, 330, 224, 202);
    fmPanel.setBounds (240, 330, 224, 202);
    panPanel.setBounds (472, 330, 240, 202);
    for (auto* c : { &lfoPanel, &amPanel, &fmPanel, &panPanel })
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

    knob (ids::rate, "k.rate", 16, 222);
    choice (ids::waveform, "c.waveform", 100, 232, 130);
    choice (ids::sync, "c.sync", 240, 232, 130);
    knob (ids::mix, "k.mix", 392, 222);
    knob (ids::gain, "k.gain", 470, 222);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (562, 224, 30, 84);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (600, 224, 30, 84);

    toggle (ids::amOn, "t.amOn", 16, 358, 120);
    knob (ids::amDepth, "k.amDepth", 16, 384);
    knob (ids::amPhase, "k.amPhase", 100, 384);

    toggle (ids::fmOn, "t.fmOn", 248, 358, 120, copper);
    knob (ids::fmDepth, "k.fmDepth", 248, 384, copper);
    knob (ids::fmPhase, "k.fmPhase", 332, 384, copper);

    const juce::Colour green (0xff8fd0a0);
    toggle (ids::panOn, "t.panOn", 480, 358, 120, green);
    knob (ids::panRange, "k.panRange", 480, 384, green);
    knob (ids::panCenter, "k.panCenter", 558, 384, green);
    knob (ids::xFactor, "k.xFactor", 636, 384, green);

    finishSetup();
    refreshFromMeters();
    startTimerHz (30);
}

TremoloVibratoPanEditor::~TremoloVibratoPanEditor()
{
    stopTimer();
}

void TremoloVibratoPanEditor::refreshFromMeters()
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
    view.repaint();
}
} // namespace ofx::tremolovibratopan
