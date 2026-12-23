#pragma once

#include "MidSideBalanceProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/StereoMeters.h>

namespace ofx::midsidebalance
{
/** Base size 660 x 270. */
class MidSideBalanceEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit MidSideBalanceEditor (MidSideBalanceProcessor& processor);
    ~MidSideBalanceEditor() override;

private:
    void timerCallback() override;

    MidSideBalanceProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel levelPanel, monPanel;
    gui::OfxKnob center, sides, low, high, punch, crossoverLow, crossoverHigh, masterGain;
    gui::CorrelationMeter corr;
};
} // namespace ofx::midsidebalance
