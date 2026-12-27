// Officina Swell - editor (base size 790 x 500).
#pragma once

#include "SwellProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <memory>
#include <vector>

namespace ofx::swell
{
/** The last five seconds: the input level as a filled shape, the gain of the swell as a line, the threshold dashed. */
class EnvelopeView : public juce::Component
{
public:
    explicit EnvelopeView (SwellProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

private:
    SwellProcessor& proc;
};

class SwellEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit SwellEditor (SwellProcessor& processor);
    ~SwellEditor() override { stopTimer(); }

private:
    void timerCallback() override;

    SwellProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelView, panelSwell, panelTrigger, panelFilter, panelOut;
    EnvelopeView view;
    gui::OfxChoice syncChoice, curveChoice, retriggerChoice, sourceChoice;
    gui::OfxMeter meterIn, meterOut;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    gui::OfxKnob* syncedKnob = nullptr; ///< has no effect while the sync choice is on
};
} // namespace ofx::swell
