// Officina Opto Compressor - editor (base size 800 x 330): a round "cell lamp" with an LED ring + controls.
#pragma once

#include "OptoCompressorProcessor.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>

#include <memory>
#include <vector>

namespace ofx::optocompressor
{
/** Round lamp whose glow follows the optical cell, surrounded by a ring of 28 segments. */
class CellLamp : public juce::Component
{
public:
    /** fraction 0..1 of the ring, readout text e.g. "-6.2". glow 0..1. */
    void setState (float fraction, float glow, const juce::String& readout, const juce::String& captionKey);
    void paint (juce::Graphics&) override;

private:
    float shownFraction = 0.0f, shownGlow = 0.0f;
    juce::String readout, captionKey;
};

class OptoCompressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit OptoCompressorEditor (OptoCompressorProcessor& processor);
    ~OptoCompressorEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    OptoCompressorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel cellPanel, levelerPanel, colorPanel;
    CellLamp lamp;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::atomic<float>* vuParam = nullptr;
    float peakIn = -100.0f, peakOut = -100.0f;
};
} // namespace ofx::optocompressor
