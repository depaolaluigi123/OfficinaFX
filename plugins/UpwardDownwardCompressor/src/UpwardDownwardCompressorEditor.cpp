#include "UpwardDownwardCompressorEditor.h"

#include "UpwardDownwardCompressorIds.h"

namespace ofx::upwarddownwardcompressor
{
using namespace gui::theme;

UpwardDownwardCompressorEditor::UpwardDownwardCompressorEditor (UpwardDownwardCompressorProcessor& p)
    : OfxEditorBase (p, 960, 250),
      proc (p),
      header (p.getState(), p.getPresets(), "Upward Downward Compressor", copper),
      pLow ("panel.low", copper), pHigh ("panel.high", copper), pLevel ("panel.level", sage),
      pOut ("panel.out", copper), pMeters ("panel.meters", copper),
      kLowLevel (p.getState(), ids::lowLevel, "k.lowLevel", copper),
      kLowThr (p.getState(), ids::lowThr, "k.lowThr", copper),
      kHighLevel (p.getState(), ids::highLevel, "k.highLevel", copper),
      kHighThr (p.getState(), ids::highThr, "k.highThr", copper),
      kGateThr (p.getState(), ids::gateThr, "k.gateThr", sage),
      kOut (p.getState(), ids::outGain, "k.outGain", copper),
      kCeil (p.getState(), ids::ceiling, "k.ceiling", copper),
      tLeveler (p.getState(), ids::leveler, "t.leveler", sage),
      tGate (p.getState(), ids::gate, "t.gate", sage),
      cSpeed (p.getState(), ids::levelerSpeed, "c.speed"),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      mGr (gui::OfxMeter::Kind::Reduction, 1, "m.gr"),
      mBoost (gui::OfxMeter::Kind::Reduction, 1, "m.boost", sage)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 960, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pLow, 8, 48, 170, 194);
    place (pHigh, 182, 48, 170, 194);
    place (pLevel, 356, 48, 262, 194);
    place (pOut, 622, 48, 170, 194);
    place (pMeters, 796, 48, 156, 194);
    place (kLowLevel, 16, 84, 74, 130);
    place (kLowThr, 96, 84, 74, 130);
    place (kHighLevel, 190, 84, 74, 130);
    place (kHighThr, 270, 84, 74, 130);
    place (tLeveler, 366, 90, 120, 26);
    place (cSpeed, 366, 122, 120, 44);
    place (tGate, 366, 182, 120, 26);
    place (kGateThr, 500, 84, 80, 130);
    place (kOut, 630, 84, 74, 130);
    place (kCeil, 710, 84, 74, 130);
    place (mOut, 806, 84, 40, 150);
    place (mGr, 856, 84, 40, 150);
    place (mBoost, 906, 84, 40, 150);
    finishSetup();
    startTimerHz (30);
}

UpwardDownwardCompressorEditor::~UpwardDownwardCompressorEditor() { stopTimer(); }

void UpwardDownwardCompressorEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    mGr.setValue (0, juce::jmax (0.0f, m.take (kMeterReduction)));
    mBoost.setValue (0, juce::jmax (0.0f, m.take (kMeterBoost)));
}
} // namespace ofx::upwarddownwardcompressor
