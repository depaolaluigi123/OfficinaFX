#pragma once

#include "TapeSimProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::tapesim
{
/** Two reels that turn at a speed that follows the transport speed while audio is playing. */
class ReelView : public juce::Component, private gui::LanguageAware
{
public:
    void setState (double turnsPerSecond, bool running, double fluxDb);
    void advance (double seconds);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    void drawReel (juce::Graphics&, juce::Point<float> centre, float radius, float angle, float tapeFraction);

    double speed = 0.0, angle = 0.0, flux = -100.0;
    bool running = false;
};

/** Base size 980 x 600. */
class TapeSimEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit TapeSimEditor (TapeSimProcessor& processor);
    ~TapeSimEditor() override;

private:
    void timerCallback() override;

    TapeSimProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel machinePanel, levelsPanel, tonePanel, motionPanel, qualityPanel, reelPanel, delayPanel, headsPanel;
    std::vector<std::unique_ptr<juce::Component>> controls;
    ReelView reels;
    gui::OfxMeter inMeter, outMeter, fluxMeter;
};
} // namespace ofx::tapesim
