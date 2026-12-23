#pragma once

#include "ReverbReducerProcessor.h"

#include <array>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>

namespace ofx::reverbreducer
{
class ReverbReducerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ReverbReducerEditor (ReverbReducerProcessor& processor);
    ~ReverbReducerEditor() override;

private:
    void timerCallback() override;

    ReverbReducerProcessor& proc;
    gui::OfxHeaderBar header;
    std::array<gui::OfxPanel, 3> pBand; // std::array: GCC 8 and 10 reject the initialisation of a plain array
    gui::OfxPanel pModel, pOut;
    std::unique_ptr<gui::OfxKnob> kReduce[3], kEnhance[3], kGain[3];
    gui::OfxKnob kXoLM, kXoMH, kTime, kSmooth, kOut;
    gui::OfxToggle tAuto;
    gui::OfxChoice cListen;
    gui::OfxMeter meter;
};
} // namespace ofx::reverbreducer
