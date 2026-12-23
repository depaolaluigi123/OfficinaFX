#pragma once

#include "AnalogizerProcessor.h"

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::analogizer
{
/** The big illuminated switch bound to the `active` parameter. */
class IlluminatedSwitch : public juce::Button, private gui::LanguageAware
{
public:
    IlluminatedSwitch (juce::RangedAudioParameter& parameter, juce::Colour accent);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    void languageChanged() override { repaint(); }

    juce::Colour accent;
    juce::ButtonParameterAttachment attachment;
};

/** Round activity LED with a small caption. The level (0..1) fades smoothly. */
class ActivityLed : public juce::Component, private gui::LanguageAware
{
public:
    ActivityLed (const juce::String& captionKey, juce::Colour accent) : key (captionKey), colour (accent) {}
    void setActive (bool on);
    bool isLit() const noexcept { return level > 0.5f; }
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }

    juce::String key;
    juce::Colour colour;
    float level = 0.0f;
};

/** Base size 560 x 300: one switch, an intensity knob, two activity LEDs, input meter on the left, output meter on the right. */
class AnalogizerEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit AnalogizerEditor (AnalogizerProcessor& processor);
    ~AnalogizerEditor() override;

private:
    void timerCallback() override;

    AnalogizerProcessor& proc;
    gui::OfxHeaderBar header;
    IlluminatedSwitch powerSwitch;
    gui::OfxKnob intensityKnob;
    ActivityLed led1, led2;
    gui::OfxMeter inMeter, outMeter;
};
} // namespace ofx::analogizer
