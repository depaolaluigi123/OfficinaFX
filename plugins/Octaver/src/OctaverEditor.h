// Officina Octaver - editor (base size 700 x 544).
#pragma once

#include "OctaverProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <memory>
#include <vector>

namespace ofx::octaver
{
/** The five voices on an octave ladder: how high each one sounds, how loud and on which side. */
class LadderView : public juce::Component
{
public:
    explicit LadderView (OctaverProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

private:
    OctaverProcessor& proc;
};

class OctaverEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit OctaverEditor (OctaverProcessor& processor);
    ~OctaverEditor() override { stopTimer(); }

private:
    void timerCallback() override;

    OctaverProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelVoices, panelSubs, panelDirect, panelOut;
    LadderView view;
    uikit::Segmented engineSelect;
    gui::OfxMeter meterIn, meterOut;
    std::vector<std::unique_ptr<uikit::LampSwitch>> switches;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
};
} // namespace ofx::octaver
