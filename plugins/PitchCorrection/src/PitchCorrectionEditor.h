#pragma once

#include "PitchCorrectionProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <array>

namespace ofx::pitchcorrection
{
/** Scrolling graph (5 s) of the detected (thin) and corrected (thick) pitch over the note lines. */
class PitchGraph : public juce::Component, private gui::LanguageAware
{
public:
    PitchGraph (PitchCorrectionProcessor& p, juce::Colour accentColour);
    void push (const PitchCorrectionProcessor::Reading& r);
    void paint (juce::Graphics&) override;

    static constexpr int kPoints = 150; // 5 s at 30 Hz

private:
    void languageChanged() override { repaint(); }

    PitchCorrectionProcessor& proc;
    juce::Colour accent;
    std::array<float, kPoints> det {}, cor {};
    int head = 0;
    float centre = 60.0f;
};

/** Big readout of the target note and the deviation of the detected pitch. */
class NoteReadout : public juce::Component, private gui::LanguageAware
{
public:
    explicit NoteReadout (juce::Colour accentColour) : accent (accentColour) {}
    void set (const PitchCorrectionProcessor::Reading& r, double referenceHz);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::Colour accent;
    PitchCorrectionProcessor::Reading reading;
    double cents = 0.0;
};

/** One octave of clickable keys, bound to custom0..11 (and to the scale choice). */
class NoteKeyboard : public juce::Component, private gui::LanguageAware
{
public:
    NoteKeyboard (PitchCorrectionProcessor& p, juce::Colour accentColour);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();

private:
    void languageChanged() override { repaint(); }
    int keyAt (juce::Point<float> pos) const;
    juce::Rectangle<float> keyBounds (int pc) const;

    PitchCorrectionProcessor& proc;
    juce::Colour accent;
    NoteSet notes;
};

/** Base size 820 x 500. */
class PitchCorrectionEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PitchCorrectionEditor (PitchCorrectionProcessor& processor);
    ~PitchCorrectionEditor() override;

    /** What the 30 Hz timer does (public so that tests can drive it). */
    void update();

private:
    void timerCallback() override { update(); }

    PitchCorrectionProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelPitch, panelScale, panelCorr;
    gui::OfxMeter meterIn, meterOut;
    PitchGraph graph;
    NoteReadout readout;
    NoteKeyboard keyboard;
    gui::OfxChoice keyChoice, scaleChoice, rangeChoice;
    gui::OfxKnob speedKnob, amountKnob, humanizeKnob, vibratoKnob, transposeKnob, referenceKnob, mixKnob, outKnob;
    gui::OfxToggle formantToggle, midiToggle;
};

/** Name of a MIDI note ("C#4", "Do#4" in Italian). */
juce::String noteName (int midi, bool withOctave);
} // namespace ofx::pitchcorrection
