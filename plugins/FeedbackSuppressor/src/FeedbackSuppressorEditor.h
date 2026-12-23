#pragma once

#include "FeedbackSuppressorProcessor.h"

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::feedbacksuppressor
{
/** Lists the notch slots (frequency, depth, lock state). Click toggles the lock, right-click deletes. */
class NotchList : public juce::Component, private gui::LanguageAware
{
public:
    explicit NotchList (FeedbackSuppressorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh() { repaint(); }

private:
    void languageChanged() override { repaint(); }
    int slotAt (juce::Point<int>) const;
    static constexpr int kRows = 12, kRowH = 18;
    FeedbackSuppressorProcessor& proc;
};

class FeedbackSuppressorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit FeedbackSuppressorEditor (FeedbackSuppressorProcessor& processor);
    ~FeedbackSuppressorEditor() override;

private:
    void timerCallback() override;

    FeedbackSuppressorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pDetect, pNotch, pList, pMeters;
    gui::OfxKnob kSens, kMax, kDepth, kWidth, kRel, kOut;
    gui::OfxChoice cMode;
    gui::OfxToggle tReset;
    NotchList list;
    gui::OfxMeter meter;
};
} // namespace ofx::feedbacksuppressor
