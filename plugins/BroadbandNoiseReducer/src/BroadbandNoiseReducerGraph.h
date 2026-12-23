#pragma once

#include "BroadbandNoiseReducerProcessor.h"

#include <ofx/gui/LanguageAware.h>

#include <array>

namespace ofx::broadbandnoisereducer
{
/** Spectrum graph: input (thin line), output (sage area), what is removed (copper area), the noise line (dashed: what
    the engine compares with the signal) and, on the right scale (0 to -60 dB), the curve of the maximum reduction with
    one numbered marker per bias band. Dragging a marker = band frequency (x) and band reduction (y), double click = reset
    of that band. The curves follow the knobs even without audio. */
class BroadbandNoiseReducerGraph : public juce::Component, private gui::LanguageAware
{
public:
    explicit BroadbandNoiseReducerGraph (BroadbandNoiseReducerProcessor& processor);

    void refresh(); // message thread, about 30 times per second

    // geometry (also used by the tests)
    juce::Rectangle<float> plot() const;
    float freqToX (double hz) const;
    double xToFreq (float x) const;
    float levelToY (double db) const;
    float reductionToY (double redDb) const;
    double yToReduction (float y) const;
    juce::Point<float> markerPosition (int band) const;
    int markerAt (juce::Point<float> p, float radius = 10.0f) const;

    // what is shown
    float lineAt (int point) const noexcept { return line[(size_t) point]; }
    float noiseAt (int point) const noexcept { return noise[(size_t) point]; }
    float reductionAt (int point) const noexcept { return reduction[(size_t) point]; }
    int getSource() const noexcept { return source; }
    bool isDragging() const noexcept { return dragging >= 0; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    static constexpr double kTopDb = 20.0, kBottomDb = -120.0, kReductionRange = 60.0;

private:
    void languageChanged() override { repaint(); }
    void endDrag();
    juce::Path linePath (const std::array<float, kPoints>& v) const;
    juce::Path areaPath (const std::array<float, kPoints>& upper, const std::array<float, kPoints>* lower) const;

    BroadbandNoiseReducerProcessor& proc;
    const AnalyzerData& data;
    Settings settings;
    std::array<float, kPoints> input, output, noise, line, reduction;
    int source = 0, dragging = -1;
    bool hovering = false;
    double hoverHz = 1000.0;
};
} // namespace ofx::broadbandnoisereducer
