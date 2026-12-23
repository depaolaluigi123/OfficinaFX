#include "ImpulseResponseLoaderEditor.h"

#include "ImpulseResponseLoaderIds.h"

namespace ofx::impulseresponseloader
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffc9a24a };
}

void IrView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (b, 4.0f);
    if (info.envelope.empty())
        return;
    const float mid = b.getCentreY(), half = b.getHeight() * 0.45f;
    const float step = b.getWidth() / (float) info.envelope.size();
    juce::Path p;
    for (size_t k = 0; k < info.envelope.size(); ++k)
    {
        const float v = std::pow (info.envelope[k], 0.4f) * half;
        const float x = b.getX() + step * (float) k;
        p.addRectangle (x, mid - v, std::max (1.0f, step), std::max (1.0f, 2.0f * v));
    }
    g.setColour (kAccent.withAlpha (0.85f));
    g.fillPath (p);
}

ImpulseResponseLoaderEditor::ImpulseResponseLoaderEditor (ImpulseResponseLoaderProcessor& p)
    : OfxEditorBase (p, 1000, 646),
      proc (p),
      header (p.getState(), p.getPresets(), "Impulse Response Loader", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1000, 40);

    auto addPanel = [&] (const char* key, int x, int y, int w, int h)
    {
        auto pn = std::make_unique<OfxPanel> (key, kAccent);
        content.addAndMakeVisible (*pn);
        pn->setBounds (x, y, w, h);
        panels.push_back (std::move (pn));
    };
    auto add = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, int w = 76)
    {
        add (std::make_unique<OfxKnob> (st, id, key, kAccent), x, y, w, 86);
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w = 96)
    {
        add (std::make_unique<OfxToggle> (st, id, key, kAccent), x, y, w, 20);
    };

    for (int s = 0; s < 2; ++s)
    {
        const int x = 8 + 496 * s;
        auto& sl = slots[s];
        sl.panel = std::make_unique<OfxPanel> (s == 0 ? "panel.slotA" : "panel.slotB", kAccent);
        content.addAndMakeVisible (*sl.panel);
        sl.panel->setBounds (x, 48, 488, 170);
        sl.source = std::make_unique<OfxChoice> (st, s == 0 ? ids::sourceA : ids::sourceB, "c.source");
        content.addAndMakeVisible (*sl.source);
        sl.source->setBounds (x + 8, 72, 150, 34);
        sl.generate.setButtonText (tr ("b.generate") + " ...");
        content.addAndMakeVisible (sl.generate);
        sl.generate.setBounds (x + 166, 78, 90, 26);
        sl.generate.onClick = [this, s]
        {
            juce::PopupMenu m;
            const int items[] = { kSourceSmallRoom, kSourceLargeHall, kSourcePlate, kSourceCab1x12, kSourceCab4x12,
                                  kSourceCab2x10 };
            const char* names[] = { "Small room", "Large hall", "Plate", "Cabinet 1x12", "Cabinet 4x12", "Cabinet 2x10" };
            for (int k = 0; k < 6; ++k)
                m.addItem (k + 1, tr (juce::String ("choice.") + names[k]));
            m.showMenuAsync (juce::PopupMenu::Options(), [this, s, items] (int r)
            {
                if (r > 0)
                    if (auto* prm = proc.getState().getParameter (s == 0 ? ids::sourceA : ids::sourceB))
                        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) items[r - 1]));
            });
        };
        sl.picker = std::make_unique<FilePicker> (kAccent);
        content.addAndMakeVisible (*sl.picker);
        sl.picker->setBounds (x + 264, 76, 216, 30);
        sl.picker->onFileChosen = [this, s] (const juce::File& f) { proc.setSlotFile (s, f); };
        sl.picker->setFile (proc.getSlotFile (s));
        sl.status.setColour (juce::Label::textColourId, textDim);
        sl.status.setFont (juce::Font (13.0f));
        content.addAndMakeVisible (sl.status);
        sl.status.setBounds (x + 8, 112, 472, 18);
        content.addAndMakeVisible (sl.view);
        sl.view.setBounds (x + 8, 134, 472, 76);
    }

    addPanel ("panel.ir", 8, 226, 984, 112);
    knob (ids::crossfadeAB, "k.crossfade", 16, 250);
    knob (ids::preDelay, "k.preDelay", 92, 250);
    knob (ids::irStart, "k.irStart", 168, 250);
    knob (ids::irLength, "k.irLength", 244, 250);
    knob (ids::stretch, "k.stretch", 320, 250);
    add (std::make_unique<OfxChoice> (st, ids::irFormat, "c.irFormat"), 410, 256, 130, 34);
    toggle (ids::reverse, "t.reverse", 560, 262);
    toggle (ids::normalize, "t.normalize", 560, 292);

    addPanel ("panel.tone", 8, 346, 640, 156);
    const char* tone[] = { ids::lowFreq, ids::lowGain, ids::lowQ, ids::midFreq, ids::midGain, ids::midQ, ids::highFreq,
                           ids::highGain, ids::highQ };
    const char* toneKeys[] = { "k.lowFreq", "k.lowGain", "k.lowQ", "k.midFreq", "k.midGain", "k.midQ", "k.highFreq",
                               "k.highGain", "k.highQ" };
    for (int k = 0; k < 9; ++k)
        knob (tone[k], toneKeys[k], 16 + 70 * k, 372, 70);

    addPanel ("panel.align", 656, 346, 336, 156);
    knob (ids::delayL, "k.delayL", 664, 372, 66);
    knob (ids::delayR, "k.delayR", 730, 372, 66);
    knob (ids::lowCut, "k.lowCut", 796, 372, 66);
    knob (ids::highCut, "k.highCut", 862, 372, 66);
    // below the knobs (they end at y = 458), not over their value text
    toggle (ids::phaseInvL, "t.phaseL", 664, 470, 80);
    toggle (ids::phaseInvR, "t.phaseR", 750, 470, 80);

    addPanel ("panel.output", 8, 510, 984, 128);
    knob (ids::inGain, "k.inGain", 16, 538);
    knob (ids::dryGain, "k.dryGain", 100, 538);
    knob (ids::wetGain, "k.wetGain", 184, 538);
    knob (ids::mix, "k.mix", 268, 538);
    knob (ids::outGain, "k.outGain", 352, 538);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (900, 532, 36, 100);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (944, 532, 36, 100);

    finishSetup();
    refresh();
    startTimerHz (20);
}

ImpulseResponseLoaderEditor::~ImpulseResponseLoaderEditor()
{
    stopTimer();
}

void ImpulseResponseLoaderEditor::refresh()
{
    auto& m = proc.getMeters();
    inMeter.setValue (0, m.take (kMeterInL));
    inMeter.setValue (1, m.take (kMeterInR));
    outMeter.setValue (0, m.take (kMeterOutL));
    outMeter.setValue (1, m.take (kMeterOutR));
    for (int s = 0; s < 2; ++s)
    {
        const auto i = proc.getSlotInfo (s);
        slots[s].view.setInfo (i);
        const char* keys[] = { "s.empty", "s.loading", "s.ok", "s.missing", "s.unreadable" };
        auto txt = tr (keys[juce::jlimit (0, 4, i.status)]);
        if (i.name.isNotEmpty())
            txt = i.name + "  -  " + txt;
        if (i.status == kStatusOk)
            txt << "  (" << juce::String (i.seconds, 2) << " s)";
        slots[s].status.setText (txt, juce::dontSendNotification);
        slots[s].status.setColour (juce::Label::textColourId,
                                   i.status == kStatusMissing || i.status == kStatusUnreadable ? meterHigh : textDim);
        slots[s].generate.setButtonText (tr ("b.generate") + " ...");
    }
}
} // namespace ofx::impulseresponseloader
