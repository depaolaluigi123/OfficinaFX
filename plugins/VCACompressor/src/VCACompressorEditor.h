// Officina VCA Compressor - editor (base size 800 x 400): needle gain-reduction meter + controls.
#pragma once

#include "VCACompressorProcessor.h"

#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::vcacompressor
{
/** Semicircular scale (0..20 dB of reduction) with a damped needle, drawn with vector paths. */
class NeedleMeter : public juce::Component
{
public:
    void setReduction (float db);
    float getShown() const noexcept { return shown; }
    void paint (juce::Graphics&) override;

private:
    float shown = 0.0f, peak = 0.0f;
    int holdCounter = 0;
};

class VCACompressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit VCACompressorEditor (VCACompressorProcessor& processor);
    ~VCACompressorEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    VCACompressorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel meterPanel, dynPanel, detPanel;
    NeedleMeter needle;
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::vcacompressor
