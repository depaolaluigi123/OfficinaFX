#pragma once

#include "PreampProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

namespace ofx::preamp
{
/** Base size 640 x 350: input panel, character panel with the five style buttons and the big colour knob,
    output panel. */
class PreampEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PreampEditor (PreampProcessor& processor);
    ~PreampEditor() override;

private:
    void timerCallback() override;

    PreampProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelIn, panelCharacter, panelOut;
    gui::OfxMeter meterIn, meterOut;
    gui::OfxKnob inputKnob, highPassKnob, colorKnob, driftKnob, outputKnob;
    uikit::Segmented styleSelect;
    gui::OfxChoice qualityChoice;
    gui::OfxToggle matchToggle;
};
} // namespace ofx::preamp
