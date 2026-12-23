#pragma once

#include "FreqShiftProcessor.h"

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <memory>

namespace ofx::fshift
{
/** Schematic line spectrum: a few input partials and where the shifter (or the ring modulator, with its feedback
    repeats) puts them. Not an analyser: it only reads the parameters. The left channel is drawn above the
    base line and, when `spread` is not 0, the right channel below it. */
class SpectrumSketch : public juce::Component, private gui::LanguageAware
{
public:
    SpectrumSketch (juce::AudioProcessorValueTreeState& state, juce::Colour accent);
    void paint (juce::Graphics&) override;

private:
    struct Line
    {
        double hz;
        double amp;
    };
    void languageChanged() override { repaint(); }
    int collect (double shiftHz, Line* out, int capacity) const;
    void drawHalf (juce::Graphics& g, juce::Rectangle<float> area, double shiftHz, bool up);

    std::atomic<float>*pMode, *pFreq, *pFine, *pSpread, *pFeedback;
    juce::Colour accent;
};

/** Base size 680 x 380: Shift panel (mode, big frequency knob, fine, spread), line spectrum, Motion (LFO and carrier),
    Feedback (amount, delay, tempo sync) and Output (meters, mix, gain). */
class FrequencyShifterEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit FrequencyShifterEditor (FrequencyShifterProcessor& processor);
    ~FrequencyShifterEditor() override;

private:
    void timerCallback() override;

    FrequencyShifterProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelShift, panelMotion, panelFeedback, panelOut;
    SpectrumSketch sketch;
    gui::OfxMeter meterIn, meterOut;
    gui::OfxKnob frequencyKnob, fineKnob, spreadKnob, lfoRateKnob, lfoDepthKnob, feedbackKnob, delayKnob, mixKnob, gainKnob;
    uikit::Segmented modeSelect;
    gui::OfxChoice waveformChoice, divisionChoice;
    gui::OfxToggle syncToggle;
};
} // namespace ofx::fshift
