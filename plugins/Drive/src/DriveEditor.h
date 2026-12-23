#pragma once

#include "DriveProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::drive
{
/** Base size 760 x 330. */
class DriveEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit DriveEditor (DriveProcessor& processor);
    ~DriveEditor() override;

private:
    void timerCallback() override;

    DriveProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel shapePanel, bandsPanel, outputPanel;
    std::vector<std::unique_ptr<juce::Component>> controls;
    gui::OfxMeter inMeter, outMeter, bandMeter;
};
} // namespace ofx::drive
