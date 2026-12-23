// Officina Transient Shaper - editor (base size 720 x 420).
#pragma once

#include "TransientShaperProcessor.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::transientshaper
{
class TransientShaperEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit TransientShaperEditor (TransientShaperProcessor& processor);
    ~TransientShaperEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    TransientShaperProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel attackPanel, sustainPanel, outPanel, bandPanel;
    gui::OfxMeter inMeter, outMeter, gainMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::transientshaper
