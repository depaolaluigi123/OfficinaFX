#pragma once

#include "AutoLevelProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::autolevel
{
/** Horizontal bar showing the fader the level control is currently applying (centre = 0 dB). */
class FaderView : public juce::Component
{
public:
    void setValues (float gain, float lo, float hi)
    {
        if (gain != g || lo != rMin || hi != rMax)
        {
            g = gain;
            rMin = lo;
            rMax = hi;
            repaint();
        }
    }
    void paint (juce::Graphics& gfx) override;

private:
    float g = 0.f, rMin = -12.f, rMax = 12.f;
};

class AutoLevelEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit AutoLevelEditor (AutoLevelProcessor& processor);
    ~AutoLevelEditor() override;

private:
    void timerCallback() override;

    AutoLevelProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel pTarget, pDetect, pOut;
    gui::OfxKnob kTarget, kMin, kMax, kSens, kMusic, kOut;
    gui::OfxChoice cSpeed, cMode;
    gui::OfxToggle tWrite;
    FaderView fader;
    gui::OfxMeter mOut;
};
} // namespace ofx::autolevel
