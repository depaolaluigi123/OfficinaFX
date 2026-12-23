// Officina Flanger - editor (base size 760 x 550).
#pragma once

#include "FlangerProcessor.h"
#include "FlangerViews.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::flanger
{
class FlangerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit FlangerEditor (FlangerProcessor& processor);
    ~FlangerEditor() override;

    /** Pulls the meter values and repaints the response (30 Hz timer; public for snapshots). */
    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    FlangerProcessor& proc;
    gui::OfxHeaderBar header;
    CombView comb;
    gui::OfxPanel sweepPanel, feedbackPanel, independentPanel;
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::flanger