#include "ADTSimEditor.h"

#include "ADTSimIds.h"

namespace ofx::adtsim
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffa58bd6 };
}

ADTSimEditor::ADTSimEditor (ADTSimProcessor& p)
    : OfxEditorBase (p, 980, 560),
      proc (p),
      header (p.getState(), p.getPresets(), "ADT Sim", kAccent),
      mainPanel ("panel.main", kAccent),
      voicePanels { gui::OfxPanel ("panel.voice1", kAccent), gui::OfxPanel ("panel.voice2", kAccent), gui::OfxPanel ("panel.voice3", kAccent),
                    gui::OfxPanel ("panel.voice4", kAccent) },
      directPanel ("panel.direct", sage),
      adtPanel ("panel.adt", kAccent),
      sourcePanel ("panel.source", kAccent),
      copyPanel ("panel.copy", copper),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 980, 40);

    mainPanel.setBounds (8, 48, 964, 96);
    content.addAndMakeVisible (mainPanel);

    auto addPage = [&] (int page, juce::Component& c, juce::Rectangle<int> r)
    {
        content.addAndMakeVisible (c);
        c.setBounds (r);
        if (page >= 0)
            pages[page].push_back (&c);
    };
    auto addOwned = [&] (int page, std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        addPage (page, *c, { x, y, w, h });
        controls.push_back (std::move (c));
    };
    auto knob = [&] (int page, const juce::String& id, const char* key, int x, int y, juce::Colour c = kAccent,
                     int w = 58, int h = 86)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, c);
        if (juce::String (key).containsIgnoreCase ("pan"))
            k->setDoubleClickValue (0.0); // a pan always returns to the centre on double click
        addOwned (page, std::move (k), x, y, w, h);
    };
    auto toggle = [&] (int page, const juce::String& id, const char* key, int x, int y, int w = 70,
                       juce::Colour c = kAccent)
    {
        addOwned (page, std::make_unique<OfxToggle> (st, id, key, c), x, y, w, 20);
    };
    auto choice = [&] (int page, const juce::String& id, const char* key, int x, int y, int w)
    {
        addOwned (page, std::make_unique<OfxChoice> (st, id, key), x, y, w, 34);
    };

    // ---- main panel
    choice (-1, ids::mode, "c.mode", 16, 76, 130);
    knob (-1, ids::outGain, "k.output", 160, 56, kAccent, 70, 84);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (870, 58, 40, 80);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (918, 58, 40, 80);

    // ---- page 0: four voices and the direct signal
    for (int k = 1; k <= kNumVoices; ++k)
    {
        const int x = 8 + (k - 1) * 190, y = 152;
        auto& panel = voicePanels[(size_t) (k - 1)];
        addPage (0, panel, { x, y, 186, 340 });
        toggle (0, ids::on (k), "t.on", x + 8, y + 30, 54);
        choice (0, ids::octave (k), "c.octave", x + 66, y + 24, 112);
        knob (0, ids::gain (k), "k.gain", x + 6, y + 64);
        knob (0, ids::pan (k), "k.pan", x + 64, y + 64);
        knob (0, ids::delay (k), "k.delay", x + 122, y + 64);
        knob (0, ids::detune (k), "k.detune", x + 6, y + 152);
        knob (0, ids::depth (k), "k.depth", x + 64, y + 152);
        knob (0, ids::rate (k), "k.rate", x + 122, y + 152);
        knob (0, ids::feedback (k), "k.feedback", x + 6, y + 240);
    }
    addPage (0, directPanel, { 772, 152, 200, 340 });
    toggle (0, ids::direct, "t.direct", 782, 180, 80, sage);
    knob (0, ids::directGain, "k.gain", 782, 206, sage);
    knob (0, ids::directPan, "k.pan", 846, 206, sage);
    toggle (0, ids::alignDirect, "t.align", 782, 300, 150, sage);
    knob (0, ids::eqLow, "k.eqLow", 782, 328, sage);
    knob (0, ids::eqHigh, "k.eqHigh", 846, 328, sage);

    // ---- page 1: tape ADT
    addPage (1, adtPanel, { 8, 152, 500, 340 });
    knob (1, ids::adtTime, "k.adtTime", 18, 182, kAccent, 70, 86);
    knob (1, ids::varispeed, "k.varispeed", 96, 182, kAccent, 70, 86);
    choice (1, ids::position, "c.position", 184, 196, 130);
    toggle (1, ids::lfoOn, "t.lfoOn", 18, 290, 70);
    choice (1, ids::lfoShape, "c.lfoShape", 96, 282, 130);
    choice (1, ids::lfoSync, "c.lfoSync", 236, 282, 130);
    knob (1, ids::lfoRate, "k.lfoRate", 18, 326, kAccent, 70, 86);
    knob (1, ids::lfoRange, "k.lfoRange", 96, 326, kAccent, 70, 86);
    knob (1, ids::flutter, "k.flutter", 174, 326, kAccent, 70, 86);
    knob (1, ids::flutterRate, "k.flutterRate", 252, 326, kAccent, 70, 86);

    addPage (1, sourcePanel, { 516, 152, 230, 340 });
    knob (1, ids::srcPan, "k.pan", 526, 182, kAccent, 64, 86);
    knob (1, ids::srcDrive, "k.drive", 594, 182, kAccent, 64, 86);
    knob (1, ids::srcLevel, "k.level", 662, 182, kAccent, 64, 86);
    toggle (1, ids::srcMute, "t.mute", 530, 290, 80);
    toggle (1, ids::srcPhase, "t.phase", 620, 290, 80);

    addPage (1, copyPanel, { 754, 152, 218, 340 });
    knob (1, ids::cpyPan, "k.pan", 762, 182, copper, 64, 86);
    knob (1, ids::cpyDrive, "k.drive", 830, 182, copper, 64, 86);
    knob (1, ids::cpyLevel, "k.level", 898, 182, copper, 64, 86);
    toggle (1, ids::cpyMute, "t.mute", 770, 290, 80, copper);
    toggle (1, ids::cpyPhase, "t.phase", 860, 290, 80, copper);

    finishSetup();
    showPage (0);
    refreshFromMeters();
    startTimerHz (30);
}

ADTSimEditor::~ADTSimEditor()
{
    stopTimer();
}

void ADTSimEditor::showPage (int page)
{
    currentPage = page;
    for (int i = 0; i < 2; ++i)
        for (auto* c : pages[i])
            c->setVisible (i == page);
}

void ADTSimEditor::refreshFromMeters()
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

    const int page = (int) proc.getState().getRawParameterValue (ids::mode)->load() == kTapeDouble ? 1 : 0;
    if (page != currentPage)
        showPage (page);
}
} // namespace ofx::adtsim