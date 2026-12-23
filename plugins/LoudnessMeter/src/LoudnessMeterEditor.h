#pragma once

#include "LoudnessMeterProcessor.h"

#include <ofx/gui/LoudnessDisplay.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::loudnessmeter
{
/** Momentary and short-term history against the target, warning band and chosen scale. */
class HistoryView : public juce::Component
{
public:
    void setData (std::vector<float> momentary, std::vector<float> shortTerm, float target, float lo, float hi, float warnMin, float warnMax)
    {
        mom = std::move (momentary);
        sho = std::move (shortTerm);
        tgt = target;
        scaleLo = lo;
        scaleHi = hi;
        wMin = warnMin;
        wMax = warnMax;
        repaint();
    }
    void paint (juce::Graphics&) override;

private:
    std::vector<float> mom, sho;
    float tgt = -23.0f, scaleLo = -41.0f, scaleHi = -14.0f, wMin = -26.0f, wMax = -20.0f;
};

/** Base size 760 x 560. */
class LoudnessMeterEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit LoudnessMeterEditor (LoudnessMeterProcessor& processor);
    ~LoudnessMeterEditor() override;

private:
    void timerCallback() override;
    void setParam (const char* id, float realValue);

    LoudnessMeterProcessor& proc;
    gui::OfxHeaderBar header;
    gui::LoudnessDisplay display;
    HistoryView history;
    gui::OfxPanel historyPanel;
    gui::OfxMeter bars;
    juce::Label overLabel;

    gui::OfxPanel targetPanel, rangePanel, optionsPanel;
    gui::OfxChoice presetChoice, scaleChoice, channelsChoice, integrationChoice, meterModeChoice;
    gui::OfxKnob targetKnob, tpKnob, gainKnob, shortMaxKnob, shortMinKnob, hpKnob, lpKnob;
    gui::OfxToggle followToggle, limiterToggle, hpToggle, lpToggle;

    int lastPreset = -1;
    std::vector<float> histM, histS;
};
} // namespace ofx::loudnessmeter
