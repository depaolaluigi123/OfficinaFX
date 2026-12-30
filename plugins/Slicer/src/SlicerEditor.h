// Officina Slicer - editor (base size 860 x 568).
#pragma once

#include "SlicerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/StepSequencerView.h>
#include <ofx/gui/UiKit.h>

#include <functional>
#include <memory>
#include <vector>

namespace ofx::slicer
{
/** A row of small on / off cells, one per step, under the bars. */
class CellRow : public juce::Component
{
public:
    CellRow (SlicerProcessor& p, const char* laneId, juce::Colour colour) : proc (p), lane (laneId), accent (colour) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    bool isOn (const Params&, int step) const noexcept;
    SlicerProcessor& proc;
    const char* lane;
    juce::Colour accent;
};

class SlicerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit SlicerEditor (SlicerProcessor& processor);
    ~SlicerEditor() override { stopTimer(); }

    enum Lane { kLevelLane = 0, kChanceLane, kPanLane, kFilterLane };
    void showLane (int lane);

private:
    void timerCallback() override;
    const char* laneId() const noexcept;

    SlicerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelSteps, panelClock, panelGate, panelLanes, panelOut;
    gui::StepSequencerView bars;
    CellRow ties, accents;
    juce::Label tieLabel, accentLabel;
    juce::TextButton laneButtons[4];
    gui::OfxChoice pattern, sync, retrigger;
    uikit::LampSwitch panOn, filterOn;
    gui::OfxMeter meterIn, meterOut;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    gui::OfxKnob* syncedKnob = nullptr; ///< has no effect while the sync choice is on
    int lane = kLevelLane;
};
} // namespace ofx::slicer
