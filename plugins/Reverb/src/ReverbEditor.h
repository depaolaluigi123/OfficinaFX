// Officina Reverb - editor (base size 1100 x 842).
#pragma once

#include "ReverbProcessor.h"
#include "ReverbViews.h"

#include <ofx/gui/EqCurveView.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::reverb
{
class ReverbEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ReverbEditor (ReverbProcessor& processor);
    ~ReverbEditor() override;

    /** Pulls meters and refreshes the displays (30 Hz timer; public for snapshots). */
    void refresh();

private:
    void timerCallback() override { refresh(); }
    void syncEqFromParameters();
    void eqBandChanged (int band, const gui::EqBand& b);
    void setParam (const char* id, float realValue);
    void updateVisibility();

    ReverbProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel reverbPanel, erPanel, tailPanel, colourPanel, eqPanel, dynPanel, mixPanel;
    gui::OfxMeter inMeter, outMeter, dynMeter;
    DecayView decayView;
    TimelineView timeline;
    gui::EqCurveView eqView;
    std::vector<std::unique_ptr<juce::Component>> controls;
    juce::Component* plateControls[2] = { nullptr, nullptr };
    bool eqDragging = false;
};
} // namespace ofx::reverb
