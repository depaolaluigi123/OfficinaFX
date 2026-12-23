#include "CompressorGateEditor.h"

#include "CompressorGateIds.h"

namespace ofx::compressorgate
{
using namespace gui;
using namespace gui::theme;

CompressorGateEditor::CompressorGateEditor (CompressorGateProcessor& p)
    : OfxEditorBase (p, 860, 500),
      proc (p),
      header (p.getState(), p.getPresets(), "Compressor Gate", copper),
      graph (p.getState()),
      inPanel ("panel.input", copper),
      compPanel ("panel.comp", copper),
      gatePanel ("panel.gate", sage),
      scPanel ("panel.sidechain", copper),
      outPanel ("panel.output", copper),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      grMeter (OfxMeter::Kind::Reduction, 2, "m.gr"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 860, 40);

    content.addAndMakeVisible (graph);
    graph.setBounds (136, 48, 500, 210);

    inPanel.setBounds (8, 48, 120, 444);
    compPanel.setBounds (136, 266, 500, 108);
    gatePanel.setBounds (136, 382, 500, 110);
    scPanel.setBounds (644, 48, 208, 252);
    outPanel.setBounds (644, 308, 208, 184);
    for (auto* c : { &inPanel, &compPanel, &gatePanel, &scPanel, &outPanel })
        content.addAndMakeVisible (*c);

    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c, int w = 60, int h = 86)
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
        c->setBounds (x, y, w, juce::String (key).isEmpty() ? 22 : 34);
        controls.push_back (std::move (c));
    };

    // input column
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (30, 76, 76, 310);
    knob (ids::inGainL, "k.inL", 12, 396, copper, 56, 90);
    knob (ids::inGainR, "k.inR", 68, 396, copper, 56, 90);

    // compressor row
    const char* compIds[] = { ids::threshold, ids::ratio, ids::knee, ids::attack, ids::release, ids::autoRelease, ids::makeup };
    const char* compKeys[] = { "k.threshold", "k.ratio", "k.knee", "k.attack", "k.release", "k.autoRel", "k.makeup" };
    for (int i = 0; i < 7; ++i)
        knob (compIds[i], compKeys[i], 142 + 60 * i, 288, copper);
    toggle (ids::compOn, "t.on", 570, 292, 62, copper);
    toggle (ids::autoMakeup, "t.auto", 570, 320, 62, copper);

    // gate row
    const char* gateIds[] = { ids::gateOpen, ids::gateClose, ids::gateRange, ids::expRatio, ids::gateAttack, ids::gateHold, ids::gateRelease };
    const char* gateKeys[] = { "k.open", "k.close", "k.range", "k.expRatio", "k.attack", "k.hold", "k.release" };
    for (int i = 0; i < 7; ++i)
        knob (gateIds[i], gateKeys[i], 142 + 60 * i, 404, sage);
    toggle (ids::gateOn, "t.on", 570, 408, 62, sage);
    choice (ids::gateMode, "", 570, 436, 62);

    // sidechain panel
    choice (ids::scSource, "c.scSource", 652, 70, 92);
    choice (ids::keyMode, "c.key", 752, 70, 92);
    choice (ids::filterMode, "c.filterMode", 652, 108, 92);
    choice (ids::filterType, "c.filterType", 752, 108, 92);
    knob (ids::filterFreq, "k.freq", 652, 146, copper, 96, 86);
    knob (ids::filterQ, "k.q", 748, 146, copper, 96, 86);
    choice (ids::detector, "c.detector", 652, 236, 92);
    toggle (ids::lookahead, "t.lookahead", 752, 250, 92, copper);
    toggle (ids::listen, "t.listen", 652, 274, 92, copper);

    // output panel
    content.addAndMakeVisible (grMeter);
    grMeter.setBounds (654, 334, 52, 144);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (712, 334, 52, 144);
    knob (ids::mix, "k.mix", 774, 326, copper, 72, 80);
    knob (ids::outGain, "k.output", 774, 408, copper, 72, 80);

    finishSetup();
    startTimerHz (30);
}

CompressorGateEditor::~CompressorGateEditor()
{
    stopTimer();
}

void CompressorGateEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    auto reduction = [&m] (int slot) { return juce::jmax (0.0f, m.take (slot)); };

    inMeter.setValue (0, level (kMeterInL));
    inMeter.setValue (1, level (kMeterInR));
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
    grMeter.setValue (0, reduction (kMeterCompReduction));
    grMeter.setValue (1, reduction (kMeterGateReduction));

    const float det = m.get (kMeterDetector);
    graph.setDetectorDb (det < -150.0f ? -100.0f : det);
}
} // namespace ofx::compressorgate
