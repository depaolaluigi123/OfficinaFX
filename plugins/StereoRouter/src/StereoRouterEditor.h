#pragma once

#include "StereoRouterProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/OfxSlider.h>

namespace ofx::stereoRouter
{
/** Base size 640 x 330. */
class StereoRouterEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit StereoRouterEditor (StereoRouterProcessor& processor);
    ~StereoRouterEditor() override;

private:
    void timerCallback() override;

    StereoRouterProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pLeft, pRight, pOut, pMeters;
    gui::OfxSlider leftToLeft, leftToRight, rightToLeft, rightToRight, outGain;
    gui::OfxToggle invertLeft, invertRight;
    gui::OfxMeter mIn, mOut;
};
} // namespace ofx::stereoRouter
