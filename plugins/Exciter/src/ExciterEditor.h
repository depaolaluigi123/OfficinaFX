#pragma once

#include "ExciterProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::exciter
{
class ExciterEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ExciterEditor (ExciterProcessor& processor);
    ~ExciterEditor() override;

private:
    void timerCallback() override;

    ExciterProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pClassic, pGlobal, pMulti;
    gui::OfxKnob kTune, kHarm, kDrive, kMix, kNoise, kPunch, kDirect, kOut;
    gui::OfxChoice cType, cMode;
    std::vector<std::unique_ptr<gui::OfxKnob>> bandKnobs;
    gui::OfxMeter mIn, mOut;
};
} // namespace ofx::exciter
