#pragma once

#include "ResonanceSuppressorProcessor.h"

#include <ofx/gui/GraphScale.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <array>

namespace ofx::resonancesuppressor
{
/** One line: what to do (or what is heard) on the left, the meaning of the two curves on the right. */
class InfoLine : public juce::Component, private gui::LanguageAware
{
public:
    InfoLine() { setInterceptsMouseClicks (false, false); }
    void setHint (const juce::String& key);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::String hintKey;
};

/** Spectrum on a log axis, the reduction hanging from the top, and the two limits of the zone, which can be
    dragged (double click = default). */
class SpectrumPanel : public juce::Component, private gui::LanguageAware
{
public:
    SpectrumPanel (juce::AudioProcessorValueTreeState& state, const AnalyzerData& data);

    /** Call at the GUI rate. */
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    juce::Rectangle<float> graph() const;
    /** Moves a limit (1 = low, 2 = high), keeping them a quarter of an octave apart. What the drag does. */
    void setMarker (int marker, double hz);
    float frequencyToX (double hz) const;
    double xToFrequency (float x) const;
    /** 0 = none, 1 = low limit, 2 = high limit (the one closest to x, within a few pixels). */
    int markerAt (float x) const;

private:
    using Curve = std::array<float, kPoints>;

    void languageChanged() override { repaint(); }
    double currentHz (int marker) const;
    juce::Point<float> position (const Curve& values, int point, bool isReduction) const;
    juce::Path line (const Curve& values, bool isReduction) const;
    juce::Path area (const Curve& values, bool isReduction) const;

    juce::AudioProcessorValueTreeState& state;
    const AnalyzerData& data;
    Curve level, reduction;
    unsigned lastFrames = 0;
    int idleTicks = 0, dragging = 0;
    gui::LogScale scale { kGraphLo, kGraphHi };
};

class ResonanceSuppressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ResonanceSuppressorEditor (ResonanceSuppressorProcessor& processor);
    ~ResonanceSuppressorEditor() override;

    /** One step of the meters and curves (normally called by the timer). */
    void refresh();
    SpectrumPanel& getSpectrum() noexcept { return spectrum; }

private:
    void timerCallback() override { refresh(); }

    ResonanceSuppressorProcessor& proc;
    gui::OfxHeaderBar header;
    InfoLine info;
    SpectrumPanel spectrum;
    gui::OfxPanel detectPanel, timePanel, outputPanel;
    gui::OfxChoice listen;
    gui::OfxToggle notes;
    gui::OfxKnob depth, sharpness, selectivity, attack, release, link, mix, gain;
    gui::OfxMeter meterIn, meterOut;
};
} // namespace ofx::resonancesuppressor
