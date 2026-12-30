// Officina Shimmer - editor (base size 832 x 546).
#pragma once

#include "ShimmerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <memory>
#include <vector>

namespace ofx::shimmer
{
/** The tail over time: the decay of the direct reverb and the climb of each pitched voice, one step per pass. */
class TailView : public juce::Component
{
public:
    explicit TailView (ShimmerProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

private:
    ShimmerProcessor& proc;
};

class ShimmerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ShimmerEditor (ShimmerProcessor& processor);
    ~ShimmerEditor() override { stopTimer(); }

private:
    void timerCallback() override;

    ShimmerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelView, panelA, panelB, panelShimmer, panelSpace, panelColour, panelOut;
    TailView view;
    gui::OfxChoice preSync;
    uikit::LampSwitch freeze;
    gui::OfxMeter meterIn, meterOut;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    gui::OfxKnob* syncedKnob = nullptr; ///< has no effect while the sync choice is on
    std::vector<std::unique_ptr<juce::TextButton>> quick;
};
} // namespace ofx::shimmer
