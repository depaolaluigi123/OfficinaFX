#pragma once

#include "BroadbandNoiseReducerGraph.h"
#include "BroadbandNoiseReducerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>

namespace ofx::broadbandnoisereducer
{
class BroadbandNoiseReducerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit BroadbandNoiseReducerEditor (BroadbandNoiseReducerProcessor& processor);
    ~BroadbandNoiseReducerEditor() override;

    BroadbandNoiseReducerGraph& getGraph() noexcept { return graph; }
    void refresh() { timerCallback(); }

private:
    void timerCallback() override;
    void setParam (const char* id, float real);

    BroadbandNoiseReducerProcessor& proc;
    gui::OfxHeaderBar header;
    BroadbandNoiseReducerGraph graph;
    gui::OfxPanel pMain, pTime, pLearn, pHiss, pBands, pDial, pMeters;
    gui::OfxKnob kAmount, kThr, kRed, kAtt, kRel, kSmooth, kTrans, kHfF, kHfG, kHissR, kHissC, kWarm, kQ;
    std::unique_ptr<gui::OfxKnob> kBand[15], kDial[6];
    gui::OfxToggle tLearn, tAdaptive, tListen, tDeHiss, tMs, tSuggest;
    gui::OfxChoice cMode, cRes;
    gui::OfxMeter mRed, mOut;
};
} // namespace ofx::broadbandnoisereducer
