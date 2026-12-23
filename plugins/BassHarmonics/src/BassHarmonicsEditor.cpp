#include "BassHarmonicsEditor.h"

#include "BassHarmonicsIds.h"

namespace ofx::bassharmonics
{
using namespace gui::theme;

BassHarmonicsEditor::BassHarmonicsEditor (BassHarmonicsProcessor& p)
    : OfxEditorBase (p, 1010, 270),
      proc (p),
      header (p.getState(), p.getPresets(), "Bass Harmonics", copper),
      pBand ("panel.band", copper), pHarm ("panel.harm", copper), pSub ("panel.sub", copper),
      pOpt ("panel.opt", copper), pOut ("panel.out", copper),
      kFreq (p.getState(), ids::frequency, "k.frequency", copper),
      kOrig (p.getState(), ids::origBass, "k.origBass", copper),
      kDirect (p.getState(), ids::direct, "k.direct", copper),
      kHarm (p.getState(), ids::harmonics, "k.harmonics", copper),
      kDecay (p.getState(), ids::harmonicsDecay, "k.harmonicsDecay", copper),
      kSub (p.getState(), ids::subAmount, "k.subAmount", sage),
      kRange (p.getState(), ids::subRange, "k.subRange", sage),
      kAlign (p.getState(), ids::subAlign, "k.subAlign", sage),
      kOut (p.getState(), ids::outGain, "k.outGain", copper),
      cMode (p.getState(), ids::mode, "c.mode"),
      cResp (p.getState(), ids::response, "c.response"),
      cHp (p.getState(), ids::highpass, "c.highpass"),
      cMon (p.getState(), ids::monitor, "c.monitor"),
      mIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1010, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pBand, 8, 48, 262, 214);
    place (pHarm, 274, 48, 168, 214);
    place (pSub, 446, 48, 254, 214);
    place (pOpt, 704, 48, 140, 214);
    place (pOut, 848, 48, 154, 214);
    place (kFreq, 16, 90, 78, 130);
    place (kOrig, 96, 90, 78, 130);
    place (kDirect, 176, 90, 78, 130);
    place (kHarm, 282, 90, 78, 130);
    place (kDecay, 362, 90, 78, 130);
    place (kSub, 454, 90, 78, 130);
    place (kRange, 534, 90, 78, 130);
    place (kAlign, 614, 90, 78, 130);
    place (cMode, 712, 84, 124, 40);
    place (cResp, 712, 126, 124, 40);
    place (cHp, 712, 168, 124, 40);
    place (cMon, 712, 210, 124, 40);
    place (kOut, 854, 90, 70, 130);
    place (mIn, 928, 84, 30, 168);
    place (mOut, 962, 84, 30, 168);
    finishSetup();
    startTimerHz (30);
}

BassHarmonicsEditor::~BassHarmonicsEditor() { stopTimer(); }

void BassHarmonicsEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    mIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::bassharmonics
