// Officina Moving Sound Source - editor (base size 800 x 600).
#pragma once

#include "MovingSoundSourceProcessor.h"
#include "MovingSoundSourceViews.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::movingsoundsource
{
class MovingSoundSourceEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit MovingSoundSourceEditor (MovingSoundSourceProcessor& processor);
    ~MovingSoundSourceEditor() override;

    /** Pulls the meter values and repaints the path view (30 Hz timer; public for snapshots). */
    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    MovingSoundSourceProcessor& proc;
    gui::OfxHeaderBar header;
    PathView pathView;
    gui::OfxPanel pathPanel, cuesPanel, motionPanel, triggerPanel;
    gui::OfxMeter outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::movingsoundsource
