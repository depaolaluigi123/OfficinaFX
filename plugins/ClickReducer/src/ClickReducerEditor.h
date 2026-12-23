#pragma once

#include "ClickReducerGraphs.h"
#include "ClickReducerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::clickreducer
{
class ClickReducerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ClickReducerEditor (ClickReducerProcessor& processor);
    ~ClickReducerEditor() override;

private:
    void timerCallback() override;

public:
    /** Pulls pending columns into the history (the timer does this; exposed for tests). */
    void refresh();
    ColumnHistory& getHistory() noexcept { return history; }
    WaveView& getWaveView() noexcept { return wave; }

private:

    ClickReducerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pPop, pClick, pCrackle, pGlobal, pMeter;
    gui::OfxToggle tPop, tClick, tCrackle, tDialogue, tMaster, tPop2, tClick2, tCrackle2;
    gui::OfxKnob kPopThr, kPopSens, kClickThr, kClickSens, kCrackleThr, kCrackleSens;
    gui::OfxKnob kShape, kReduction, kVoice, kLow, kHigh;
    gui::OfxChoice monitor;
    gui::OfxMeter meter;
    ColumnHistory history;
    WaveView wave;
    DetectorView dPop, dClick, dCrackle;
};
} // namespace ofx::clickreducer
