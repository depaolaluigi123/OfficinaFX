#pragma once

#include "StereoWidthProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/StereoMeters.h>

namespace ofx::stereowidth
{
/** Base size 780 x 396. */
class StereoWidthEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit StereoWidthEditor (StereoWidthProcessor& processor);
    ~StereoWidthEditor() override;

private:
    void timerCallback() override;

    StereoWidthProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel imagePanel, lowWidthPanel, spreadPanel, scopePanel;
    gui::OfxKnob gain, width, rotation, asymmetry, midGain, sideGain, shuffle, shuffleFreq, bassTrim, spreadLow,
        spreadMid, spreadHigh, mix, monoBelow;
    gui::OfxChoice inputFormat, outputFormat, mode;
    gui::OfxToggle swapLR, invL, invR, midMute, sideMute;
    gui::Goniometer scope;
    gui::CorrelationMeter corr;
    juce::Label widthLabel;
};
} // namespace ofx::stereowidth
