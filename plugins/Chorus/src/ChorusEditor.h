// Officina Chorus - editor (base size 624 x 330).
#pragma once

#include "ChorusProcessor.h"
#include "ChorusView.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

namespace ofx::chorus
{
class ChorusEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ChorusEditor (ChorusProcessor& processor);
    ~ChorusEditor() override;

private:
    void timerCallback() override;

    ChorusProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelView, panelMeters, panelMod, panelStereo, panelOut;
    ChorusView view;
    gui::OfxMeter meterIn, meterOut;
    uikit::Segmented modeSelect;
    gui::OfxKnob rateKnob, depthKnob, delayKnob, voicesKnob, widthKnob, lowCutKnob, toneKnob, mixKnob, gainKnob;
};
} // namespace ofx::chorus
