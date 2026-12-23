#pragma once

#include "BreathReducerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::breathreducer
{
class BreathReducerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit BreathReducerEditor (BreathReducerProcessor& processor);
    ~BreathReducerEditor() override;

private:
    void timerCallback() override;

    BreathReducerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pDetect, pReduce, pRoom, pMonitor, pMeter;
    gui::OfxKnob kEnergy, kBreath, kReduction, kFadeIn, kFadeOut, kRoom;
    gui::OfxChoice monitor;
    gui::OfxMeter meter;
};
} // namespace ofx::breathreducer
