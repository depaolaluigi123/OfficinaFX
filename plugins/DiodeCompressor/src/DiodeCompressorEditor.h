// Officina Diode Compressor - editor (base size 780 x 364): bead lanes for compressor / limiter reduction + controls.
#pragma once

#include "DiodeCompressorProcessor.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <memory>
#include <vector>

namespace ofx::diodecompressor
{
/** Thin lane with a glowing bead that slides from the right edge to the left as the reduction grows. */
class BeadLane : public juce::Component
{
public:
    BeadLane (const juce::String& captionKey, juce::Colour beadColour, float rangeDb)
        : caption (captionKey), colour (beadColour), range (rangeDb) {}
    void setReduction (float db);
    void paint (juce::Graphics&) override;

private:
    juce::String caption;
    juce::Colour colour;
    float range, shown = 0.0f;
};

class DiodeCompressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit DiodeCompressorEditor (DiodeCompressorProcessor& processor);
    ~DiodeCompressorEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    DiodeCompressorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel meterPanel, compPanel, limPanel;
    BeadLane compLane, limitLane;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::diodecompressor
