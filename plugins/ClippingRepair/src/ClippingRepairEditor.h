#pragma once

#include "ClippingRepairProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::clippingrepair
{
/** Level histogram of what was played: positive samples up, negative ones down (mirrored), bar heights on a
    log scale, x axis in dBFS. The region at and above the threshold is tinted; the threshold line can be
    dragged (double click = default). */
class LevelView : public juce::Component, private gui::LanguageAware
{
public:
    LevelView (ClippingRepairProcessor& processor, juce::RangedAudioParameter& thresholdParam);

    /** Call at the GUI rate: reads the counts and repaints. */
    void refresh();

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    static constexpr double kViewLoDb = -36.0, kViewHiDb = 3.0;

    void languageChanged() override { repaint(); }
    juce::Rectangle<float> plot() const;
    float xOfDb (double db) const;
    double dbOfX (float x) const;
    double thresholdDb() const;
    bool nearLine (float x) const;
    void dragTo (float x);

    ClippingRepairProcessor& proc;
    juce::RangedAudioParameter& param;
    Counts positive {}, negative {};
    bool dragging = false;
};

/** One line under the view: what was found on the left, what is being repaired on the right. */
class InfoLine : public juce::Component
{
public:
    InfoLine() { setInterceptsMouseClicks (false, false); }
    void setTexts (const juce::String& left, const juce::String& right);
    void paint (juce::Graphics&) override;

private:
    juce::String leftText, rightText;
};

/** Base size 720 x 400. */
class ClippingRepairEditor : public gui::OfxEditorBase, private gui::LanguageAware, private juce::Timer
{
public:
    explicit ClippingRepairEditor (ClippingRepairProcessor& processor);
    ~ClippingRepairEditor() override;

    /** One step of the meters, the histogram and the text (normally called by the timer). */
    void refresh();

private:
    enum class Search { idle, found, none };

    void timerCallback() override { refresh(); }
    void languageChanged() override;
    void find();

    ClippingRepairProcessor& proc;
    gui::OfxHeaderBar header;
    LevelView view;
    InfoLine info;
    gui::OfxPanel pDetection, pRepair, pOutput, pLevels;
    juce::TextButton findButton;
    gui::OfxKnob kThreshold, kStrength, kOutGain;
    gui::OfxChoice quality, monitor;
    gui::OfxMeter mIn, mOut;

    Search search = Search::idle;
    double foundDb = 0.0;
    unsigned lastPublish = 0;
    int idleTicks = 0, boostAge = 0;
    float boostShown = -200.0f;
};
} // namespace ofx::clippingrepair
