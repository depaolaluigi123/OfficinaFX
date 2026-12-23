#pragma once

#include "LoudnessWaveshaperProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::loudnesswaveshaper
{
/** Draws the current transfer curve. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (core::OfxProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    core::OfxProcessor& proc;
};

class LoudnessWaveshaperEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit LoudnessWaveshaperEditor (LoudnessWaveshaperProcessor& processor);
    ~LoudnessWaveshaperEditor() override;

private:
    void timerCallback() override;

    LoudnessWaveshaperProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pShaper, pOut, pMeters;
    gui::OfxKnob kIn, kEffect, kCurve, kOut;
    gui::OfxToggle tSplit, tClip, tOn;
    CurveView curveView;
    gui::OfxMeter mIn, mOut;
};
} // namespace ofx::loudnesswaveshaper
