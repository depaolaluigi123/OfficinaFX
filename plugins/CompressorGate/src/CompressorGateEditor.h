// Officina Compressor Gate - editor (base size 860 x 500).
#pragma once

#include "CompressorGateProcessor.h"
#include "TransferGraph.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::compressorgate
{
class CompressorGateEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit CompressorGateEditor (CompressorGateProcessor& processor);
    ~CompressorGateEditor() override;

    /** Pulls the meter values and repaints (called by the 30 Hz timer; public for snapshots). */
    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    CompressorGateProcessor& proc;

    gui::OfxHeaderBar header;
    TransferGraph graph;
    gui::OfxPanel inPanel, compPanel, gatePanel, scPanel, outPanel;
    gui::OfxMeter inMeter, grMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::compressorgate
