#pragma once

#include "PseudoStereoProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/StereoMeters.h>

namespace ofx::pseudostereo
{
/** Base size 720 x 358. */
class PseudoStereoEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PseudoStereoEditor (PseudoStereoProcessor& processor);
    ~PseudoStereoEditor() override;

private:
    void timerCallback() override;

    PseudoStereoProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel synthPanel, outPanel, monPanel;
    gui::OfxKnob spread, density, centerFreq, sweeps, lfSpread, shape, tweak, delay, xFeed, width, rotation, inGain;
    gui::OfxChoice mode;
    gui::OfxToggle swapLR, invL, invR;
    gui::CorrelationMeter corr;
};
} // namespace ofx::pseudostereo
