#include "ReverbReducerEditor.h"

#include "ReverbReducerIds.h"

namespace ofx::reverbreducer
{
using namespace gui::theme;

ReverbReducerEditor::ReverbReducerEditor (ReverbReducerProcessor& p)
    : OfxEditorBase (p, 720, 332),
      proc (p),
      header (p.getState(), p.getPresets(), "Reverb Reducer", copper),
      pBand { gui::OfxPanel ("panel.low", copper), gui::OfxPanel ("panel.mid", copper), gui::OfxPanel ("panel.high", copper) },
      pModel ("panel.model", sage), pOut ("panel.out", sage),
      kXoLM (p.getState(), ids::xoverLowMid, "k.xoLM", sage),
      kXoMH (p.getState(), ids::xoverMidHigh, "k.xoMH", sage),
      kTime (p.getState(), ids::reverbTime, "k.time", sage),
      kSmooth (p.getState(), ids::smoothing, "k.smoothing", sage),
      kOut (p.getState(), ids::outGain, "k.out", sage),
      tAuto (p.getState(), ids::reverbAuto, "t.auto", sage),
      cListen (p.getState(), ids::listen, "c.listen"),
      meter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    for (int b = 0; b < 3; ++b)
    {
        kReduce[b] = std::make_unique<gui::OfxKnob> (p.getState(), ids::reduce[b], "k.reduce", copper);
        kEnhance[b] = std::make_unique<gui::OfxKnob> (p.getState(), ids::enhance[b], "k.enhance", copper);
        kGain[b] = std::make_unique<gui::OfxKnob> (p.getState(), ids::bandGain[b], "k.gain", copper);
    }
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 720, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    for (int b = 0; b < 3; ++b)
    {
        const int x = 8 + b * 238;
        place (pBand[(size_t) b], x, 48, 232, 134);
        place (*kReduce[b], x + 4, 76, 74, 100);
        place (*kEnhance[b], x + 79, 76, 74, 100);
        place (*kGain[b], x + 154, 76, 74, 100);
    }
    place (pModel, 8, 190, 472, 134);
    place (kXoLM, 14, 218, 84, 100);
    place (kXoMH, 102, 218, 84, 100);
    place (tAuto, 196, 222, 100, 24);
    place (kTime, 196, 248, 84, 70);
    place (kSmooth, 300, 218, 84, 100);
    place (pOut, 488, 190, 224, 134);
    place (cListen, 496, 218, 100, 36);
    place (kOut, 496, 258, 84, 62);
    place (meter, 640, 216, 56, 104);
    finishSetup();
    startTimerHz (30);
}

ReverbReducerEditor::~ReverbReducerEditor()
{
    stopTimer();
}

void ReverbReducerEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::reverbreducer
