// Officina Neural Amp - editor, base size 900 x 480. GPLv3.
#pragma once

#include "NeuralAmpProcessor.h"

#include <ofx/gui/FilePicker.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::neuralAmp
{
class NeuralAmpEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit NeuralAmpEditor (NeuralAmpProcessor& processor);
    ~NeuralAmpEditor() override;

private:
    void timerCallback() override;
    void refreshPickers();

    NeuralAmpProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelModel, panelCab, panelGate, panelAmp, panelEq, panelComp, panelReverb;
    gui::OfxMeter meterIn, meterOut;
    gui::OfxKnob gateThresholdKnob, gainKnob, levelKnob, bassKnob, midKnob, trebleKnob, compThresholdKnob, compLevelKnob,
        reverbKnob;
    gui::OfxToggle gateToggle, eqToggle, compToggle;
    gui::OfxChoice reverbTypeChoice;
    gui::FilePicker modelPicker, cabPicker;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace ofx::neuralAmp
