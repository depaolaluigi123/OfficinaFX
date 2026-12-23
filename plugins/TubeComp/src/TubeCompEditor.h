// Officina Tube Comp - editor (base size 840 x 404): two channel strips, glass "tube" meters, link and colour.
#pragma once

#include "TubeCompProcessor.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::tubecomp
{
/** Vertical glass capsule filled from the top with a warm glow as the gain reduction grows. */
class TubeBar : public juce::Component
{
public:
    explicit TubeBar (const juce::String& captionKey) : caption (captionKey) {}
    void setReduction (float db);
    void paint (juce::Graphics&) override;

private:
    juce::String caption;
    float shown = 0.0f;
};

class TubeCompEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit TubeCompEditor (TubeCompProcessor& processor);
    ~TubeCompEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    TubeCompProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel ch1Panel, ch2Panel, tubePanel, globalPanel;
    TubeBar tube1 { "m.gr1" }, tube2 { "m.gr2" };
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::tubecomp
