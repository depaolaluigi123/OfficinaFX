#pragma once

#include "BassHarmonicsProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::bassharmonics
{
class BassHarmonicsEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit BassHarmonicsEditor (BassHarmonicsProcessor& processor);
    ~BassHarmonicsEditor() override;

private:
    void timerCallback() override;

    BassHarmonicsProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pBand, pHarm, pSub, pOpt, pOut;
    gui::OfxKnob kFreq, kOrig, kDirect, kHarm, kDecay, kSub, kRange, kAlign, kOut;
    gui::OfxChoice cMode, cResp, cHp, cMon;
    gui::OfxMeter mIn, mOut;
};
} // namespace ofx::bassharmonics
