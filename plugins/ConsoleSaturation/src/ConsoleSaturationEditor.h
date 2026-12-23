#pragma once

#include "ConsoleSaturationProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::consolesaturation
{
/** Base size 660 x 340. */
class ConsoleSaturationEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ConsoleSaturationEditor (ConsoleSaturationProcessor& processor);
    ~ConsoleSaturationEditor() override;

private:
    void timerCallback() override;

    ConsoleSaturationProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel modelPanel, drivePanel, tonePanel, stereoPanel;
    std::vector<std::unique_ptr<juce::Component>> controls;
    gui::OfxMeter inMeter, outMeter, driveMeter;
};
} // namespace ofx::consolesaturation
