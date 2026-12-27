// Officina Vibe - editor (base size 700 x 486).
#pragma once

#include "VibeProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <memory>
#include <vector>

namespace ofx::vibe
{
/** The lamp, as bright as it is now. */
class LampView : public juce::Component
{
public:
    explicit LampView (VibeProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

private:
    VibeProcessor& proc;
};

/** The response of the stages from +12 to -60 dB, with the scales outside the plot so that no curve covers them. */
class ResponseView : public juce::Component
{
public:
    std::function<double (double)> response, secondary; ///< dB at hz; a secondary below -500 is not drawn
    juce::Colour accent;
    void paint (juce::Graphics&) override;
};

class VibeEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit VibeEditor (VibeProcessor& processor);
    ~VibeEditor() override { stopTimer(); }

private:
    void timerCallback() override;

    VibeProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelView, panelSweep, panelStages, panelOut;
    LampView lamp;
    ResponseView curve;
    uikit::Segmented modeSelect;
    gui::OfxChoice syncChoice;
    gui::OfxMeter meterIn, meterOut;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    gui::OfxKnob* syncedKnob = nullptr; ///< has no effect while the sync choice is on
};
} // namespace ofx::vibe
