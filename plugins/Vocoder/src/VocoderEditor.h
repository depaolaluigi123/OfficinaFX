#pragma once

#include "VocoderProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>
#include <vector>

namespace ofx::vocoder
{
/** Bars with the modulator level of every analysis band. */
class BandView : public juce::Component
{
public:
    explicit BandView (VocoderProcessor& p) : proc (p) {}
    void paint (juce::Graphics& g) override;

private:
    VocoderProcessor& proc;
};

/** Base size 1000 x 660. */
class VocoderEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit VocoderEditor (VocoderProcessor& processor);
    ~VocoderEditor() override;

private:
    void timerCallback() override;

    VocoderProcessor& proc;
    gui::OfxHeaderBar header;
    std::vector<std::unique_ptr<gui::OfxPanel>> panels;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
    std::vector<std::unique_ptr<gui::OfxToggle>> toggles;
    std::vector<std::unique_ptr<gui::OfxChoice>> choices;
    BandView bandView;
    gui::OfxMeter meter;
};
} // namespace ofx::vocoder
