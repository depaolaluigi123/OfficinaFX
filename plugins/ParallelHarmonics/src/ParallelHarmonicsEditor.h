#pragma once

#include "ParallelHarmonicsProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::parallelharmonics
{
class ParallelHarmonicsEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ParallelHarmonicsEditor (ParallelHarmonicsProcessor& processor);
    ~ParallelHarmonicsEditor() override;

private:
    void timerCallback() override;

    ParallelHarmonicsProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pEdge, pBody, pGlobal;
    gui::OfxKnob kDepth, kMix, kOut;
    gui::OfxChoice cMode, cTape;
    gui::OfxToggle tEqBypass;
    gui::OfxMeter mIn, mOut;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    std::vector<std::unique_ptr<gui::OfxChoice>> choices;
};
} // namespace ofx::parallelharmonics
