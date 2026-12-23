// Officina Tremolo Vibrato Pan - editor (base size 720 x 540).
#pragma once

#include "TremoloVibratoPanProcessor.h"
#include "TremoloVibratoPanViews.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::tremolovibratopan
{
class TremoloVibratoPanEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit TremoloVibratoPanEditor (TremoloVibratoPanProcessor& processor);
    ~TremoloVibratoPanEditor() override;

    /** Pulls the meter values and repaints the display (30 Hz timer; public for snapshots). */
    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    TremoloVibratoPanProcessor& proc;
    gui::OfxHeaderBar header;
    LfoView view;
    gui::OfxPanel lfoPanel, amPanel, fmPanel, panPanel;
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::tremolovibratopan
