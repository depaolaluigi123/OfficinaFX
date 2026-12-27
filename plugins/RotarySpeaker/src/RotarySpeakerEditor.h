// Officina Rotary Speaker - editor (base size 784 x 470).
#pragma once

#include "RotarySpeakerProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <memory>
#include <vector>

namespace ofx::rotary
{
/** The horn and the drum seen from above, turning as fast as they really do, with the two microphones. */
class RotorView : public juce::Component
{
public:
    explicit RotorView (RotaryProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

    /** Screen angles (radians, clockwise from the top; the listener is at the bottom) as the engine hears them: a channel is
        loudest when the mouth of the rotor points at its microphone. Channel 0 is left. */
    static double micDirection (int channel, double micAngleDegrees) noexcept
    {
        const double half = micAngleDegrees * juce::MathConstants<double>::pi / 360.0;
        return juce::MathConstants<double>::pi + (channel == 0 ? half : -half);
    }
    static double rotorDirection (int rotor, double phaseCycles, double micAngleDegrees) noexcept
    {
        const double turn = juce::MathConstants<double>::twoPi * phaseCycles;
        return micDirection (0, micAngleDegrees) + (rotor == 0 ? turn : -turn); // the drum turns the other way
    }

private:
    RotaryProcessor& proc;
};

class RotaryEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit RotaryEditor (RotaryProcessor& processor);
    ~RotaryEditor() override { stopTimer(); }

private:
    void timerCallback() override;

    RotaryProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelView, panelHorn, panelDrum, panelAmp, panelMics, panelOut;
    RotorView view;
    uikit::Segmented speedSelect;
    gui::OfxMeter meterIn, meterOut;
    gui::OfxChoice midiChoice;
    std::vector<std::unique_ptr<gui::OfxKnob>> knobs;
};
} // namespace ofx::rotary
