#include "HumReducerEditor.h"

#include "HumReducerIds.h"

namespace ofx::humreducer
{
using namespace gui::theme;

HumReducerEditor::HumReducerEditor (HumReducerProcessor& p)
    : OfxEditorBase (p, 640, 344),
      proc (p),
      header (p.getState(), p.getPresets(), "Hum Reducer", copper),
      pComb ("panel.comb", copper), pDepth ("panel.depth", copper), pHpf ("panel.hpf", sage),
      pLevel ("panel.level", sage),
      kFreq (p.getState(), ids::frequency, "k.frequency", copper),
      kHarm (p.getState(), ids::harmonics, "k.harmonics", copper),
      kQ (p.getState(), ids::q, "k.q", copper),
      kSens (p.getState(), ids::sensitivity, "k.sensitivity", copper),
      kSlope (p.getState(), ids::slope, "k.slope", copper),
      kHpf (p.getState(), ids::hpfFreq, "k.hpfFreq", sage),
      kIn (p.getState(), ids::inGain, "k.inGain", sage),
      kOut (p.getState(), ids::outGain, "k.outGain", sage),
      tAuto (p.getState(), ids::autoFreq, "t.auto", copper),
      tEven (p.getState(), ids::includeEven, "t.even", copper),
      tHpf (p.getState(), ids::hpfOn, "t.on", sage),
      tTone (p.getState(), ids::testTone, "t.tone", sage),
      tListen (p.getState(), ids::listen, "t.listen", sage),
      cType (p.getState(), ids::filterType, "c.filter"),
      cHpfSlope (p.getState(), ids::hpfSlope, "c.slope"),
      meter (gui::OfxMeter::Kind::Level, 2, "m.level")
{
    for (int k = 0; k < 8; ++k)
        kDepth[k] = std::make_unique<gui::OfxKnob> (p.getState(), ids::gain[k], "k.d" + juce::String (k + 1), copper);

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 640, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pComb, 8, 48, 424, 150);
    place (kFreq, 14, 74, 76, 94);
    place (kHarm, 92, 74, 76, 94);
    place (kQ, 170, 74, 76, 94);
    place (kSens, 248, 74, 76, 94);
    place (tAuto, 334, 76, 92, 24);
    place (tEven, 334, 104, 92, 24);
    place (cType, 334, 134, 92, 36);

    place (pDepth, 8, 206, 424, 130);
    for (int k = 0; k < 8; ++k)
        place (*kDepth[k], 12 + k * 42, 230, 42, 100);
    place (kSlope, 350, 230, 76, 100);

    place (pHpf, 440, 48, 192, 150);
    place (tHpf, 450, 74, 100, 24);
    place (kHpf, 450, 102, 76, 94);
    place (cHpfSlope, 534, 108, 92, 36);

    place (pLevel, 440, 206, 192, 130);
    place (kIn, 442, 230, 56, 100);
    place (kOut, 498, 230, 56, 100);
    place (tTone, 556, 232, 74, 24);
    place (tListen, 556, 260, 74, 24);
    place (meter, 576, 288, 50, 44);

    finishSetup();
    startTimerHz (30);
}

HumReducerEditor::~HumReducerEditor()
{
    stopTimer();
}

void HumReducerEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOut)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterRemoved)));
}
} // namespace ofx::humreducer
