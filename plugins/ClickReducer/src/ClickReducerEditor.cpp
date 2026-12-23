#include "ClickReducerEditor.h"

#include "ClickReducerIds.h"

namespace ofx::clickreducer
{
using namespace gui::theme;

ClickReducerEditor::ClickReducerEditor (ClickReducerProcessor& p)
    : OfxEditorBase (p, 760, 560),
      proc (p),
      header (p.getState(), p.getPresets(), "Click Reducer", copper),
      pPop ("panel.pop", copper), pClick ("panel.click", copper), pCrackle ("panel.crackle", copper),
      pGlobal ("panel.global", sage), pMeter ("panel.levels", sage),
      tPop (p.getState(), ids::popOn, "t.on", copper),
      tClick (p.getState(), ids::clickOn, "t.on", copper),
      tCrackle (p.getState(), ids::crackleOn, "t.on", copper),
      tDialogue (p.getState(), ids::dialogue, "t.dialogue", sage),
      tMaster (p.getState(), ids::master, "t.master", sage),
      tPop2 (p.getState(), ids::popDouble, "t.double", copper),
      tClick2 (p.getState(), ids::clickDouble, "t.double", copper),
      tCrackle2 (p.getState(), ids::crackleDouble, "t.double", copper),
      kPopThr (p.getState(), ids::popThr, "k.threshold", copper),
      kPopSens (p.getState(), ids::popSens, "k.sensitivity", copper),
      kClickThr (p.getState(), ids::clickThr, "k.threshold", copper),
      kClickSens (p.getState(), ids::clickSens, "k.sensitivity", copper),
      kCrackleThr (p.getState(), ids::crackleThr, "k.threshold", copper),
      kCrackleSens (p.getState(), ids::crackleSens, "k.sensitivity", copper),
      kShape (p.getState(), ids::shape, "k.shape", sage),
      kReduction (p.getState(), ids::reduction, "k.reduction", sage),
      kVoice (p.getState(), ids::voiceThr, "k.voice", sage),
      kLow (p.getState(), ids::lowFreq, "k.lowFreq", sage),
      kHigh (p.getState(), ids::highFreq, "k.highFreq", sage),
      monitor (p.getState(), ids::monitor, "c.monitor"),
      meter (gui::OfxMeter::Kind::Level, 2, "m.level"),
      wave (history),
      dPop (history, p.getState(), Kind::pop, ids::popOn, ids::popThr),
      dClick (history, p.getState(), Kind::click, ids::clickOn, ids::clickThr),
      dCrackle (history, p.getState(), Kind::crackle, ids::crackleOn, ids::crackleThr)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 760, 40);

    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (wave, 8, 46, 744, 132);
    const int py = 186, ph = 230, pw = 242;
    const int xs[3] = { 8, 259, 510 };
    place (pPop, xs[0], py, pw, ph);
    place (pClick, xs[1], py, pw, ph);
    place (pCrackle, xs[2], py, pw, ph);
    gui::OfxToggle* tg[3] = { &tPop, &tClick, &tCrackle };
    gui::OfxToggle* td[3] = { &tPop2, &tClick2, &tCrackle2 };
    gui::OfxKnob* k1[3] = { &kPopThr, &kClickThr, &kCrackleThr };
    gui::OfxKnob* k2[3] = { &kPopSens, &kClickSens, &kCrackleSens };
    DetectorView* dv[3] = { &dPop, &dClick, &dCrackle };
    for (int i = 0; i < 3; ++i)
    {
        place (*tg[i], xs[i] + 12, py + 28, 84, 24);
        place (*td[i], xs[i] + 100, py + 28, 136, 24);
        place (*dv[i], xs[i] + 8, py + 56, pw - 16, 80);
        place (*k1[i], xs[i] + 14, py + 138, 94, 90);
        place (*k2[i], xs[i] + 134, py + 138, 94, 90);
    }
    const int gy = 424;
    place (pGlobal, 8, gy, 640, 128);
    const int kx[5] = { 16, 120, 224, 328, 432 };
    gui::OfxKnob* kg[5] = { &kShape, &kReduction, &kVoice, &kLow, &kHigh };
    for (int i = 0; i < 5; ++i)
        place (*kg[i], kx[i], gy + 28, 98, 96);
    place (tDialogue, 544, gy + 32, 98, 24);
    place (tMaster, 544, gy + 60, 98, 24);
    place (monitor, 544, gy + 88, 98, 34);
    place (pMeter, 656, gy, 96, 128);
    place (meter, 670, gy + 28, 68, 96);

    finishSetup();
    p.getColumnFifo().setReaderActive (true);
    startTimerHz (30);
}

ClickReducerEditor::~ClickReducerEditor()
{
    stopTimer();
    proc.getColumnFifo().setReaderActive (false);
}

void ClickReducerEditor::refresh()
{
    if (history.drain (proc.getColumnFifo()))
    {
        wave.repaint();
        dPop.repaint();
        dClick.repaint();
        dCrackle.repaint();
    }
}

void ClickReducerEditor::timerCallback()
{
    refresh();
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOut)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterRemoved)));
}
} // namespace ofx::clickreducer
