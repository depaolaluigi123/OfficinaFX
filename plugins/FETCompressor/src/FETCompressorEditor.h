// Officina FET Compressor - editor (base size 800 x 348): segmented ladders + controls.
#pragma once

#include "FETCompressorProcessor.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <memory>
#include <vector>

namespace ofx::fetcompressor
{
/** Horizontal ladder of rectangular segments; lit from the left up to `fraction`. */
class SegmentLadder : public juce::Component
{
public:
    SegmentLadder (int segments, bool reduction) : numSegments (segments), isReduction (reduction) {}
    void setFraction (float f, const juce::String& readoutText, const juce::String& captionText);
    void paint (juce::Graphics&) override;

private:
    int numSegments;
    bool isReduction;
    float shown = 0.0f, peak = 0.0f;
    int hold = 0;
    juce::String readout, caption;
};

class FETCompressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit FETCompressorEditor (FETCompressorProcessor& processor);
    ~FETCompressorEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    FETCompressorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel meterPanel, compPanel, colorPanel;
    SegmentLadder mainLadder { 32, true }, inLadder { 32, false };
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::atomic<float>* meterParam = nullptr;
    float peakOut = -100.0f;
};
} // namespace ofx::fetcompressor
