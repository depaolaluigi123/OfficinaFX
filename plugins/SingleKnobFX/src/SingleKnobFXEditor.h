#pragma once

#include "SingleKnobFXProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::singleknobfx
{
class SingleKnobFXEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit SingleKnobFXEditor (SingleKnobFXProcessor& processor);
    ~SingleKnobFXEditor() override;

private:
    void timerCallback() override;
    void updateVisibility();

    SingleKnobFXProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panel;
    gui::OfxChoice typeChoice, rateChoice;
    gui::OfxKnob mainKnob, resKnob, inKnob, offKnob;
    gui::OfxMeter meter;
    int shownType = -1;
};
} // namespace ofx::singleknobfx
