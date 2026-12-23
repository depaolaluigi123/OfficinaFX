#pragma once

#include "SpectrumAnalyzerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/SpectrumView.h>
#include <ofx/gui/StereoMeters.h>
#include <ofx/gui/TabBar.h>

namespace ofx::spectrumanalyzer
{
/** Half-disc display: angle = left/right position of a third-octave band, radius = its level. */
class PositionView : public juce::Component
{
public:
    void setBands (const std::vector<BandPosition>& b)
    {
        bands = b;
        repaint();
    }
    void paint (juce::Graphics&) override;

private:
    std::vector<BandPosition> bands;
};

/** Base size 700 x 450. */
class SpectrumAnalyzerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit SpectrumAnalyzerEditor (SpectrumAnalyzerProcessor& processor);
    ~SpectrumAnalyzerEditor() override;

private:
    void timerCallback() override;
    void showPage (int page);
    void updateSpectrum();

    SpectrumAnalyzerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::TabBar tabs;
    int page = 0;

    gui::SpectrumView spectrum;
    gui::OfxPanel displayPanel;
    gui::OfxChoice bandsChoice, detectorChoice, weightingChoice, sourceChoice, responseChoice, resolutionChoice;
    gui::OfxToggle holdToggle, freezeToggle;
    juce::TextButton clearButton;

    gui::OfxPanel positionPanel, gonioPanel;
    PositionView positionView;
    gui::Goniometer gonio;
    gui::CorrelationMeter corrBar;

    gui::OfxPanel levelsPanel;
    gui::OfxMeter peakMeter, rmsMeter, tpMeter;
    gui::CorrelationMeter corrBar2;
    juce::Label readout;
    float holdL = -200.0f, holdR = -200.0f, tpHoldL = -200.0f, tpHoldR = -200.0f;

    std::vector<float> dispA, dispB, dispHold;
    std::vector<double> scratch;
    std::vector<BandPosition> positions;
};
} // namespace ofx::spectrumanalyzer
