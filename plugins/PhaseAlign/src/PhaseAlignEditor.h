#pragma once

#include "PhaseAlignProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <memory>

namespace ofx::phasealign
{
/** Waveform overlay of the last capture. */
class WaveOverlay : public juce::Component
{
public:
    void setResult (const CaptureResult& r)
    {
        result = r;
        repaint();
    }
    void paint (juce::Graphics&) override;

private:
    CaptureResult result;
};

/** Base size 760 x 470. */
class PhaseAlignEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PhaseAlignEditor (PhaseAlignProcessor& processor);
    ~PhaseAlignEditor() override;

private:
    void timerCallback() override;
    void applyCapture();
    void updateVisibility();
    void setParam (const char* id, float realValue);

    struct PathUi
    {
        PathUi (PhaseAlignEditor& e, const char* panelKey, const char* flip, const char* gain, const char* delay,
                const char* t1, const char* f1, const char* q1, const char* t2, const char* f2, const char* q2);
        gui::OfxPanel panel;
        gui::OfxToggle flip;
        gui::OfxKnob gain, delay;
        gui::OfxChoice type1, type2;
        gui::OfxKnob freq1, q1, freq2, q2;
    };

    PhaseAlignProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxChoice modeChoice, monitorChoice;
    juce::TextButton captureButton, applyButton;
    juce::Label resultLabel;
    WaveOverlay overlay;
    CaptureResult lastResult;
    bool captureConsumed = true;
    int lastMode = -1;

    std::unique_ptr<PathUi> pathA, pathB;

    gui::OfxPanel xoverPanel, subLPanel, subRPanel;
    gui::OfxKnob xoverKnob, subDelayL, subGainL, subDelayR, subGainR;
    gui::OfxToggle linkToggle, soloTops, soloSubs, subPhaseL, subPhaseR;
};
} // namespace ofx::phasealign
