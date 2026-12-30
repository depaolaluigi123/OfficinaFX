// Officina Feedback - editor (base size 790 x 500).
#pragma once

#include "FeedbackProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <array>
#include <memory>
#include <vector>

namespace ofx::feedback
{
/** The detected note, the pitch of the howl and how the howl has grown over the last seconds. */
class GrowthView : public juce::Component
{
public:
    explicit GrowthView (FeedbackProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

private:
    FeedbackProcessor& proc;
};

/** Hold: the large part holds while the mouse is down; the small one latches it. The parameter stays a plain switch. */
class HoldButton : public juce::Component
{
public:
    HoldButton (juce::AudioProcessorValueTreeState& state, juce::Colour accentColour);
    ~HoldButton() override { release(); }

    bool isLatching() const noexcept { return latch; }
    juce::Rectangle<int> latchArea() const noexcept { return getLocalBounds().withTrimmedLeft (getWidth() - 52); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { release(); }

private:
    void release();

    juce::RangedAudioParameter& param;
    juce::Colour accent;
    bool on = false, latch = false, pressed = false;
    juce::ParameterAttachment attachment;
};

class FeedbackEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit FeedbackEditor (FeedbackProcessor& processor);
    ~FeedbackEditor() override { stopTimer(); }

private:
    void timerCallback() override;

    FeedbackProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelView, panelTime, panelPitch, panelDirect, panelOut;
    GrowthView view;
    gui::OfxChoice engine, harmonic, range;
    HoldButton hold;
    uikit::LampSwitch driveOn;
    gui::OfxMeter meterIn, meterOut;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
};
} // namespace ofx::feedback
