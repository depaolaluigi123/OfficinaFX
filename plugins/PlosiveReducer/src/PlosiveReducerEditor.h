#pragma once

#include "PlosiveReducerProcessor.h"

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <vector>

namespace ofx::plosivereducer
{
/** Scrolling history (about 4 s at 30 values per second) of the low-band level (line) and of the reduction
    (bars hanging from the top). */
class HistoryView : public juce::Component, private gui::LanguageAware
{
public:
    static constexpr int kPoints = 120;

    explicit HistoryView (juce::Colour accent);
    void push (float lowDb, float reductionDb);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }

    juce::Colour accent;
    std::vector<float> low, red;
    int head = 0;
    juce::Path linePath, fillPath;
};

/** Small lamp that lights while a thump is being reduced (no counter). */
class ThumpLamp : public juce::Component, private gui::LanguageAware
{
public:
    explicit ThumpLamp (juce::Colour accent);
    void setLit (bool lit);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }

    juce::Colour accent;
    bool on = false;
};

/** Base size 560 x 320: IN meter, history and the four detection knobs (Reduction is the big one), OUT meter with
    output gain and the monitor switch. */
class PlosiveReducerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit PlosiveReducerEditor (PlosiveReducerProcessor& processor);
    ~PlosiveReducerEditor() override;

    /** One refresh step (called by the 30 Hz timer; tests may call it directly). */
    void update();

private:
    void timerCallback() override { update(); }

    PlosiveReducerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelIn, panelHistory, panelControl, panelOut;
    gui::OfxMeter meterIn, meterOut;
    HistoryView history;
    ThumpLamp lamp;
    gui::OfxKnob sensitivityKnob, reductionKnob, frequencyKnob, recoveryKnob, outGainKnob;
    gui::OfxChoice monitorChoice;
    int lampHold = 0;
};
} // namespace ofx::plosivereducer
