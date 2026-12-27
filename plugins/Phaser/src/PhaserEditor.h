// Officina Phaser - editor (base size 800 x 560).
#pragma once

#include "PhaserProcessor.h"
#include "PhaserViews.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::phaser
{
class PhaserEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PhaserEditor (PhaserProcessor& processor);
    ~PhaserEditor() override;

    /** Pulls the meter values and repaints the response (30 Hz timer; public for snapshots). */
    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    PhaserProcessor& proc;
    gui::OfxHeaderBar header;
    NotchView view;
    gui::OfxPanel sweepPanel, feedbackPanel, outputPanel;
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
    juce::Component *notchesControl = nullptr, *stagesControl = nullptr;
};
} // namespace ofx::phaser
