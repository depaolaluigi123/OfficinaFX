// Officina Multiband Compressor - editor (base size 1000 x 690).
#pragma once

#include "MultibandCompressorProcessor.h"

#include <ofx/gui/BandStrip.h>
#include <ofx/gui/GraphScale.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/TabBar.h>

#include <memory>
#include <vector>

namespace ofx::multibandcompressor
{
/** Frequency display: band regions with their gain change, draggable crossover handles and
    draggable dynamic-band nodes (horizontal = frequency, vertical = static gain). */
class BandDisplay : public juce::Component, private gui::LanguageAware
{
public:
    explicit BandDisplay (juce::AudioProcessorValueTreeState& state);

    void setGains (const float* bandDb, const float* dynDb);

    /** Pixel position of a crossover line / of a dynamic node (component coordinates), for hit tests. */
    float crossoverX (int index) const;
    juce::Point<float> dynNodePosition (int index) const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void languageChanged() override { repaint(); }
    float value (const char* id) const;
    void setParam (const char* id, float realValue);
    void gesture (const char* id, bool begin);
    juce::Rectangle<float> plotArea() const;
    int numBands() const;
    void effectiveCrossovers (double* out) const;

    juce::AudioProcessorValueTreeState& apvts;
    gui::LogScale scale { 20.0, 20000.0 };
    float bandGain[kMaxBands] {}, dynGain[kNumDyn] {};
    int dragCrossover = -1, dragDyn = -1;
};

class MultibandCompressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit MultibandCompressorEditor (MultibandCompressorProcessor& processor);
    ~MultibandCompressorEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }
    void showPage (int page);

    MultibandCompressorProcessor& proc;
    gui::OfxHeaderBar header;
    BandDisplay display;
    gui::TabBar tabs;
    gui::OfxPanel globalPanel, dyn1Panel, dyn2Panel;
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<std::unique_ptr<gui::BandStrip>> strips;
    std::vector<juce::Component*> bandsPage, dynPage;
    float gainsBand[kMaxBands] {}, gainsDyn[kNumDyn] {};
};
} // namespace ofx::multibandcompressor
