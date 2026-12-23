// Officina Sibilance Reducer - editor (base size 780 x 400).
#pragma once

#include "SibilanceReducerProcessor.h"

#include <ofx/gui/GraphScale.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::sibilancereducer
{
/** Frequency display: detection and suppression bands over a log axis, with the current reduction. */
class BandView : public juce::Component, private gui::LanguageAware
{
public:
    explicit BandView (juce::AudioProcessorValueTreeState& state);

    void setReduction (float db) { reduction = db; repaint(); }
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    float value (const char* id) const;

    juce::AudioProcessorValueTreeState& apvts;
    gui::LogScale scale { 1000.0, 16000.0 };
    float reduction = 0.0f;
};

class SibilanceReducerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit SibilanceReducerEditor (SibilanceReducerProcessor& processor);
    ~SibilanceReducerEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }

    SibilanceReducerProcessor& proc;
    gui::OfxHeaderBar header;
    BandView view;
    gui::OfxPanel detPanel, suppPanel, dynPanel, meterPanel;
    gui::OfxMeter inMeter, outMeter, grMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
};
} // namespace ofx::sibilancereducer
