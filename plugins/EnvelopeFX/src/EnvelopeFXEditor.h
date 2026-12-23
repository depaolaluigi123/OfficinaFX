// Officina EnvelopeFX - editor (base size 800 x 566).
#pragma once

#include "EnvelopeFXProcessor.h"
#include "EnvelopeFXViews.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::envelopefx
{
class EnvelopeFXEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit EnvelopeFXEditor (EnvelopeFXProcessor& processor);
    ~EnvelopeFXEditor() override;

    /** Pulls the meter values and repaints the envelope view (30 Hz timer; public for snapshots). */
    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    EnvelopeFXProcessor& proc;
    gui::OfxHeaderBar header;
    EnvView envView;
    gui::OfxPanel shapePanel, detectorPanel, sweepPanel, delayPanel;
    gui::OfxMeter outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::envelopefx
