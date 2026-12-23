#pragma once

#include "AmpProcessor.h"

#include <ofx/gui/FilePicker.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

namespace ofx::amp
{
/** Speaker with a draggable microphone: horizontal = position (centre of the cone to its edge), vertical = distance. */
class MicView : public juce::Component, private gui::LanguageAware
{
public:
    explicit MicView (juce::AudioProcessorValueTreeState& state);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void languageChanged() override { repaint(); }
    juce::Rectangle<float> getPadArea() const;
    juce::Point<float> getMicPosition() const;
    void applyFromMouse (const juce::MouseEvent&);

    juce::RangedAudioParameter *posParam, *distParam;
    std::unique_ptr<juce::ParameterAttachment> posAttachment, distAttachment;
    float pos = 0.35f, dist = 0.15f;
    bool dragging = false;
};

/** Note, cents and a needle, drawn over the pedal strip and the head while the tuner is on. */
class TunerView : public juce::Component, private gui::LanguageAware
{
public:
    explicit TunerView (AmpProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void update();

    /** Nearest note of the equal-tempered scale (A4 = 440 Hz): name with octave and the deviation in cents. */
    static juce::String noteName (double hz, double& cents);

private:
    void languageChanged() override { repaint(); }

    AmpProcessor& proc;
    float shownHz = 0.0f;
    bool shownVoiced = false;
};

/** Base size 900 x 520: pedal strip (input, gate, compressor, wah, pedal), head, cabinet. */
class AmpEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit AmpEditor (AmpProcessor& processor);
    ~AmpEditor() override;


private:
    class CabinetNote;
    void timerCallback() override;

    AmpProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelInput, panelGate, panelComp, panelWah, panelPedal, panelHead, panelCab;
    gui::OfxMeter meterIn, meterOut;
    gui::OfxKnob inputKnob, gateThresholdKnob, compAmountKnob, wahPositionKnob, wahSensKnob, pedalDriveKnob, pedalToneKnob,
        pedalLevelKnob, gainKnob, bassKnob, midKnob, trebleKnob, presenceKnob, masterKnob, sagKnob, micPositionKnob,
        micDistanceKnob, outputKnob;
    gui::OfxToggle gateToggle, compToggle, brightToggle, tunerToggle;
    gui::OfxChoice wahModeChoice, pedalChoice, cabinetChoice, qualityChoice;
    uikit::Segmented channelSelect;
    gui::FilePicker irPicker;
    MicView micView;
    TunerView tunerView;
    std::unique_ptr<CabinetNote> cabNote;
};
} // namespace ofx::amp
