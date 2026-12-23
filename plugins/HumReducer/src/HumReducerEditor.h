#pragma once

#include "HumReducerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>

namespace ofx::humreducer
{
class HumReducerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit HumReducerEditor (HumReducerProcessor& processor);
    ~HumReducerEditor() override;

private:
    void timerCallback() override;

    HumReducerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pComb, pDepth, pHpf, pLevel;
    gui::OfxKnob kFreq, kHarm, kQ, kSens, kSlope, kHpf, kIn, kOut;
    std::unique_ptr<gui::OfxKnob> kDepth[8];
    gui::OfxToggle tAuto, tEven, tHpf, tTone, tListen;
    gui::OfxChoice cType, cHpfSlope;
    gui::OfxMeter meter;
};
} // namespace ofx::humreducer
