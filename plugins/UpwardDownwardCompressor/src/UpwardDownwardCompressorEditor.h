#pragma once

#include "UpwardDownwardCompressorProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::upwarddownwardcompressor
{
class UpwardDownwardCompressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit UpwardDownwardCompressorEditor (UpwardDownwardCompressorProcessor& processor);
    ~UpwardDownwardCompressorEditor() override;

private:
    void timerCallback() override;

    UpwardDownwardCompressorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pLow, pHigh, pLevel, pOut, pMeters;
    gui::OfxKnob kLowLevel, kLowThr, kHighLevel, kHighThr, kGateThr, kOut, kCeil;
    gui::OfxToggle tLeveler, tGate;
    gui::OfxChoice cSpeed;
    gui::OfxMeter mOut, mGr, mBoost;
};
} // namespace ofx::upwarddownwardcompressor
