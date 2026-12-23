#include "TransientShaperEditor.h"

#include "TransientShaperIds.h"

namespace ofx::transientshaper
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff6fa8d6 }; // steel blue for this plugin
    const juce::Colour kAccent2 { 0xffd6a86f };
}

TransientShaperEditor::TransientShaperEditor (TransientShaperProcessor& p)
    : OfxEditorBase (p, 720, 420),
      proc (p),
      header (p.getState(), p.getPresets(), "Transient Shaper", kAccent),
      attackPanel ("panel.attack", kAccent),
      sustainPanel ("panel.sustain", kAccent2),
      outPanel ("panel.output", kAccent),
      bandPanel ("panel.bands", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      gainMeter (OfxMeter::Kind::Reduction, 2, "m.atk", kAccent)
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 720, 40);

    attackPanel.setBounds (8, 48, 220, 196);
    sustainPanel.setBounds (236, 48, 220, 196);
    outPanel.setBounds (464, 48, 248, 196);
    bandPanel.setBounds (8, 252, 704, 160);
    for (auto* c : { &attackPanel, &sustainPanel, &outPanel, &bandPanel })
        content.addAndMakeVisible (*c);

    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c, int w = 64, int h = 86)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, c);
        content.addAndMakeVisible (*k);
        k->setBounds (x, y, w, h);
        controls.push_back (std::move (k));
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w, juce::Colour c)
    {
        auto t = std::make_unique<OfxToggle> (st, id, key, c);
        content.addAndMakeVisible (*t);
        t->setBounds (x, y, w, 20);
        controls.push_back (std::move (t));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, 34);
        controls.push_back (std::move (c));
    };

    knob (ids::attack, "k.amount", 14, 78, kAccent);
    knob (ids::attackSens, "k.sens", 82, 78, kAccent);
    knob (ids::attackDuration, "k.duration", 150, 78, kAccent);
    choice (ids::attackShape, "c.shape", 20, 188, 110);

    knob (ids::sustain, "k.amount", 242, 78, kAccent2);
    knob (ids::sustainSens, "k.sens", 310, 78, kAccent2);
    knob (ids::sustainDuration, "k.duration", 378, 78, kAccent2);
    choice (ids::sustainShape, "c.shape", 248, 188, 110);

    knob (ids::mix, "k.mix", 472, 78, kAccent, 60, 86);
    knob (ids::outGain, "k.output", 536, 78, kAccent, 60, 86);
    choice (ids::guard, "c.guard", 472, 188, 84);
    choice (ids::listen, "c.listen", 562, 188, 90);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (604, 74, 34, 104);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (642, 74, 34, 104);
    content.addAndMakeVisible (gainMeter);
    gainMeter.setBounds (680, 74, 28, 104);

    // multiband panel
    choice (ids::mode, "c.mode", 16, 282, 110);
    for (int k = 0; k < 3; ++k)
        knob (ids::xover[k], k == 0 ? "k.xover1" : k == 1 ? "k.xover2" : "k.xover3", 20 + 66 * k, 322, kAccent, 64, 86);
    for (int b = 0; b < 4; ++b)
    {
        const int x = 232 + 118 * b;
        toggle (ids::bandOn[b], "t.on", x + 4, 276, 100, kAccent);
        knob (ids::bandAttack[b], "panel.attack", x - 4, 300, kAccent, 56, 98);
        knob (ids::bandSustain[b], "panel.sustain", x + 54, 300, kAccent2, 56, 98);
    }

    finishSetup();
    startTimerHz (30);
}

TransientShaperEditor::~TransientShaperEditor()
{
    stopTimer();
}

void TransientShaperEditor::refreshFromMeters()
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
    gainMeter.setValue (0, juce::jmax (0.0f, m.take (kMeterAttackGain)));
    gainMeter.setValue (1, juce::jmax (0.0f, m.take (kMeterSustainGain)));
}
} // namespace ofx::transientshaper
