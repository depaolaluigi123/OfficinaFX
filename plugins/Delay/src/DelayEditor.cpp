#include "DelayEditor.h"

#include "DelayIds.h"

namespace ofx::delay
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff5aa9c9 };
}

double DelayEditor::registerTap (std::vector<double>& history, double nowMs)
{
    if (! history.empty() && nowMs - history.back() > 2000.0)
        history.clear();
    history.push_back (nowMs);
    if (history.size() > 5)
        history.erase (history.begin());
    if (history.size() < 2)
        return -1.0;
    return (history.back() - history.front()) / (double) (history.size() - 1);
}

DelayEditor::DelayEditor (DelayProcessor& p)
    : OfxEditorBase (p, 1000, 660),
      proc (p),
      header (p.getState(), p.getPresets(), "Delay", kAccent),
      delayPanel ("panel.delay", kAccent),
      tonePanel ("panel.tone", kAccent),
      stereoPanel ("panel.stereo", kAccent),
      echoPanel ("panel.echo", kAccent),
      tapPanel ("panel.multitap", kAccent),
      bandPanel ("panel.multiband", kAccent),
      machinePanel ("panel.machine", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      duckMeter (OfxMeter::Kind::Reduction, 1, "m.duck", sage),
      echoView (p.getState()),
      timeline (p.getState()),
      machineView (p),
      tapButton ("t.tap")
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1000, 40);

    delayPanel.setBounds (8, 48, 330, 200);
    tonePanel.setBounds (346, 48, 380, 200);
    stereoPanel.setBounds (734, 48, 258, 200);
    for (auto* c : { &delayPanel, &tonePanel, &stereoPanel })
        content.addAndMakeVisible (*c);
    echoPanel.setBounds (8, 256, 984, 396);
    tapPanel.setBounds (8, 256, 984, 396);
    bandPanel.setBounds (8, 256, 984, 396);
    machinePanel.setBounds (8, 256, 984, 396);
    for (auto* c : { &echoPanel, &tapPanel, &bandPanel, &machinePanel })
        content.addAndMakeVisible (*c);
    pages[0].push_back (&echoPanel);
    pages[1].push_back (&tapPanel);
    pages[2].push_back (&bandPanel);
    pages[3].push_back (&machinePanel);

    auto addTo = [&] (int page, std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        if (page >= 0)
            pages[page].push_back (c.get());
        controls.push_back (std::move (c));
    };
    auto knob = [&] (int page, const juce::String& id, const char* key, int x, int y, int w = 74, int h = 86)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, kAccent);
        if (juce::String (key).containsIgnoreCase ("pan"))
            k->setDoubleClickValue (0.0); // a pan always returns to the centre on double click
        auto* made = k.get();
        addTo (page, std::move (k), x, y, w, h);
        if (id == ids::modRate || id == ids::modDepth || juce::String (key).startsWith ("k.mod"))
            modKnobs.push_back (made);
        return made;
    };
    auto toggle = [&] (int page, const juce::String& id, const char* key, int x, int y, int w = 80)
    {
        addTo (page, std::make_unique<OfxToggle> (st, id, key, kAccent), x, y, w, 20);
    };
    auto choice = [&] (int page, const juce::String& id, const char* key, int x, int y, int w)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        auto* made = c.get();
        addTo (page, std::move (c), x, y, w, 34);
        return made;
    };

    // ---- main delay panel
    choice (-1, ids::engine, "c.engine", 16, 72, 104);
    choice (-1, ids::sync, "c.sync", 128, 72, 100);
    content.addAndMakeVisible (tapButton);
    tapButton.setBounds (236, 86, 60, 22);
    tapButton.onClick = [this] { tapPressed(); };
    knob (-1, ids::time, "k.time", 16, 116);
    knob (-1, ids::feedback, "k.feedback", 94, 116);
    knob (-1, ids::mix, "k.mix", 172, 116);
    knob (-1, ids::outGain, "k.output", 250, 116);
    {
        auto t = std::make_unique<OfxToggle> (st, ids::reverse, "t.reverse", kAccent);
        reverseToggle = t.get();
        addTo (-1, std::move (t), 16, 214, 150, 20);
    }

    // ---- tone and motion
    characterChoice = choice (-1, ids::character, "c.character", 354, 72, 104);
    toggle (-1, ids::freeze, "t.freeze", 470, 82, 78);
    toggle (-1, ids::phaseL, "t.phaseL", 552, 82, 82);
    toggle (-1, ids::phaseR, "t.phaseR", 638, 82, 82);
    const char* toneIds[] = { ids::hiPass, ids::loPass, ids::modRate, ids::modDepth };
    const char* toneKeys[] = { "k.hiPass", "k.loPass", "k.modRate", "k.modDepth" };
    const int toneX[] = { 350, 424, 498, 606, 722 }; // the modulation names need more room
    for (int i = 0; i < 4; ++i)
        knob (-1, toneIds[i], toneKeys[i], toneX[i], 116, toneX[i + 1] - toneX[i]);
    toggle (-1, ids::modOn, "t.modOn", 424, 212, 122); // under the modulation pair
    toggle (-1, ids::modMono, "t.modMono", 552, 212, 168);

    // ---- stereo and ducking
    knob (-1, ids::width, "k.width", 742, 72, 70);
    knob (-1, ids::duck, "k.duck", 816, 72, 70);
    knob (-1, ids::duckRelease, "k.duckRelease", 742, 160, 70);
    knob (-1, ids::offset, "k.offset", 816, 160, 70);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (888, 74, 34, 164);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (926, 74, 34, 164);
    content.addAndMakeVisible (duckMeter);
    duckMeter.setBounds (958, 74, 28, 164);

    // ---- page 0: echo preview
    content.addAndMakeVisible (echoView);
    echoView.setBounds (20, 284, 960, 358);
    pages[0].push_back (&echoView);

    {
        auto k = std::make_unique<OfxKnob> (st, ids::diffusion, "k.diffusion", kAccent);
        diffusionKnob = k.get();
        addTo (0, std::move (k), 894, 290, 86, 96);
    }

    // ---- page 1: multi-tap
    content.addAndMakeVisible (timeline);
    timeline.setBounds (16, 282, 968, 92);
    pages[1].push_back (&timeline);
    toggle (1, ids::snap, "t.snap", 900, 260, 80);
    for (int s = 0; s <= kNumTaps; ++s)
    {
        const int x = 16 + s * 138;
        const bool fb = s == kNumTaps;
        int y = 380;
        if (fb)
        {
            choice (1, ids::fbSource, "c.fbSource", x + 4, y, 128);
            y += 36;
            choice (1, ids::fbTapSync, "c.sync", x + 4, y, 128);
            y += 38;
            knob (1, ids::fbTapTime, "k.time", x + 2, y, 66, 80);
            knob (1, ids::fbTapGain, "k.gain", x + 68, y, 66, 80);
            y += 80;
            knob (1, ids::fbTapPan, "k.pan", x + 2, y, 66, 80);
            knob (1, ids::fbTapFreq, "k.freq", x + 68, y, 66, 80);
            y += 82;
            choice (1, ids::fbTapFilter, "c.filter", x + 4, y, 128);
        }
        else
        {
            const int k = s + 1;
            toggle (1, ids::tapOn (k), "t.on", x + 4, y, 60);
            y += 22;
            choice (1, ids::tapSync (k), "c.sync", x + 4, y, 128);
            y += 38;
            knob (1, ids::tapTime (k), "k.time", x + 2, y, 66, 80);
            knob (1, ids::tapGain (k), "k.gain", x + 68, y, 66, 80);
            y += 80;
            knob (1, ids::tapPan (k), "k.pan", x + 2, y, 66, 80);
            knob (1, ids::tapFreq (k), "k.freq", x + 68, y, 66, 80);
            y += 82;
            choice (1, ids::tapFilter (k), "c.filter", x + 4, y, 128);
        }
    }

    // ---- page 2: multiband
    for (int b = 1; b <= kNumBands; ++b)
    {
        const int x = 16 + (b - 1) * 300;
        toggle (2, ids::bandMute (b), "t.mute", x + 4, 284, 70);
        choice (2, ids::bandSync (b), "c.sync", x + 84, 280, 120);
        knob (2, ids::bandTime (b), "k.time", x + 4, 330, 70);
        knob (2, ids::bandFeedback (b), "k.feedback", x + 76, 330, 70);
        knob (2, ids::bandGain (b), "k.gain", x + 148, 330, 70);
        knob (2, ids::bandCross (b), "k.cross", x + 220, 330, 70);
        knob (2, ids::bandModRate (b), "k.modRate", x + 4, 428, 120);
        knob (2, ids::bandModDepth (b), "k.modDepth", x + 128, 428, 120);
    }
    knob (2, ids::split1, "k.split1", 916, 284, 70);
    knob (2, ids::split2, "k.split2", 916, 384, 70);

    // ---- page 3: tape transport / magnetic drum
    content.addAndMakeVisible (machineView);
    machineView.setBounds (20, 284, 960, 332);
    pages[3].push_back (&machineView);
    static const char* headKeys[kNumHeads] = { "t.head1", "t.head2", "t.head3", "t.head4" };
    for (int k = 0; k < kNumHeads; ++k)
    {
        auto t = std::make_unique<OfxToggle> (st, ids::headOn (k + 1), headKeys[k], kAccent);
        headToggles[(size_t) k] = t.get();
        addTo (3, std::move (t), 220 + 150 * k, 624, 110, 20);
    }
    // tape and drum: one column per playback head at the right of the machine; the record head below
    static const char* levelKeys[kNumHeads] = { "k.headVolume", "k.headVolume", "k.headVolume", "k.headVolume" };
    for (int k = 0; k < kNumHeads; ++k)
    {
        const int x = 592 + 97 * k;
        headControls.push_back (knob (-1, ids::headLevel (k + 1), levelKeys[k], x + 8, 336, 80, 86));
        headControls.push_back (knob (-1, ids::headPan (k + 1), "k.pan", x + 8, 436, 80, 86));
    }
    headControls.push_back (choice (-1, ids::drumRecord, "c.record", 676, 548, 220));

    finishSetup();
    showPage (0);
    refreshFromMeters();
    startTimerHz (30);
}

DelayEditor::~DelayEditor()
{
    stopTimer();
}

void DelayEditor::showPage (int page)
{
    currentPage = page;
    for (int i = 0; i < 4; ++i)
        for (auto* c : pages[i])
            c->setVisible (i == page);
}

void DelayEditor::tapPressed()
{
    const double ms = registerTap (tapHistory, juce::Time::getMillisecondCounterHiRes());
    if (ms <= 0.0)
        return;
    auto& st = proc.getState();
    if (auto* t = st.getParameter (ids::time))
        t->setValueNotifyingHost (t->convertTo0to1 ((float) juce::jlimit (1.0, 4000.0, ms)));
    if (auto* s = st.getParameter (ids::sync))
        s->setValueNotifyingHost (0.0f);
}

void DelayEditor::refreshFromMeters()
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
    duckMeter.setValue (0, juce::jmax (0.0f, m.take (kMeterDuck)) * 24.0f);

    const int engine = (int) proc.getState().getRawParameterValue (ids::engine)->load();
    reverseToggle->setEnabled (engine <= kPingPong);
    reverseToggle->setAlpha (engine <= kPingPong ? 1.0f : 0.35f);
    characterChoice->setEnabled (! isMachine (engine));
    characterChoice->setAlpha (isMachine (engine) ? 0.35f : 1.0f);
    const int page = isMachine (engine) ? 3 : engine <= kPingPong || engine == kDiffuse ? 0 : engine == kMultiTap ? 1 : 2;
    if (page != currentPage)
        showPage (page);
    if (page == 0)
        echoView.repaint();
    else if (page == 1)
        timeline.repaint();
    else if (page == 3)
        machineView.repaint();

    // tape and drum have the switches over the columns at the right; the oil can in a row under the machine
    const bool columns = hasRecordHeads (engine);
    const int heads = headsFor (engine);
    for (int k = 0; k < kNumHeads; ++k)
    {
        auto* t = headToggles[(size_t) k];
        if (columns)
            t->setBounds (592 + 97 * k + 2, 304, 94, 20);
        else
            t->setBounds (500 - 75 * heads + 150 * k + 20, 624, 110, 20);
        t->setVisible (page == 3 && k < heads);
    }
    for (auto* c : headControls)
        c->setVisible (columns);
    machineView.setBounds (20, 284, columns ? 564 : 960, columns ? 360 : 332);

    const bool modOn = proc.getState().getRawParameterValue (ids::modOn)->load() > 0.5f;
    for (auto* c : modKnobs)
        c->setAlpha (modOn ? 1.0f : 0.35f);

    // the diffusion knob takes some room from the echo view
    diffusionKnob->setVisible (engine == kDiffuse);
    echoView.setBounds (20, 284, engine == kDiffuse ? 864 : 960, 358);
}
} // namespace ofx::delay
