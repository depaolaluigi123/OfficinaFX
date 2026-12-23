#pragma once

#include "RIAAPhonoEQProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::riaaphonoeq
{
/** Frequency response of the selected curve (20 Hz - 20 kHz, +-24 dB). */
class RiaaCurveView : public juce::Component
{
public:
    explicit RiaaCurveView (RiaaProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    RiaaProcessor& proc;
};

/** Base size 560 x 300. */
class RiaaEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit RiaaEditor (RiaaProcessor& processor);
    ~RiaaEditor() override;

private:
    void timerCallback() override;

    RiaaProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel eqPanel, responsePanel;
    gui::OfxChoice modeChoice, curveChoice;
    gui::OfxKnob gainKnob;
    RiaaCurveView curveView;
    gui::OfxMeter inMeter, outMeter;
};
} // namespace ofx::riaaphonoeq
