#pragma once

#include "TunerProcessor.h"

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::tuner
{
/** The big display: note name with octave, frequency, cents scale with needle, "too low / too high" arrows and
    the string chips of the instrument tunings. Polls the processor at 30 Hz. */
class TunerDisplay : public juce::Component, private gui::LanguageAware, private juce::Timer
{
public:
    TunerDisplay (TunerProcessor& processor, juce::Colour accent);
    ~TunerDisplay() override;

    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    void timerCallback() override;

    TunerProcessor& proc;
    juce::Colour accent;
    TunerProcessor::Reading reading;
    int tuning = 0, transpose = 0;
    float needle = 0.0f; ///< displayed position, cents
    float fade = 0.0f;   ///< 0 = idle, 1 = a note is shown
};

/** Base size 560 x 340: input meter, display + settings, output meter. */
class TunerEditor : public gui::OfxEditorBase
{
public:
    explicit TunerEditor (TunerProcessor& processor);
    ~TunerEditor() override;

private:
    class MeterTimer : private juce::Timer
    {
    public:
        explicit MeterTimer (std::function<void()> f) : fn (std::move (f)) { startTimerHz (30); }
        ~MeterTimer() override { stopTimer(); }

    private:
        void timerCallback() override { fn(); }
        std::function<void()> fn;
    };

    TunerProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelSettings;
    gui::OfxMeter meterIn, meterOut;
    TunerDisplay display;
    gui::OfxKnob referenceKnob, transposeKnob;
    gui::OfxChoice tuningChoice;
    gui::OfxToggle muteToggle;
    MeterTimer meterTimer;
};
} // namespace ofx::tuner
