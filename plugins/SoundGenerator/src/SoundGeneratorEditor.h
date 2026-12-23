#pragma once

#include "SoundGeneratorProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <algorithm>
#include <array>
#include <memory>

namespace ofx::soundgenerator
{
/** Big round power button bound to the `on` parameter: dark when off, clearly red (with a glow) when running. */
class PowerButton : public juce::Component, private gui::LanguageAware
{
public:
    PowerButton (juce::AudioProcessorValueTreeState& state, const juce::String& paramId);

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isOn() const noexcept { return on; }

private:
    void languageChanged() override { repaint(); }

    juce::RangedAudioParameter* param;
    bool on = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Grid of buttons for the `signal` choice, each with a small drawn picture of the waveform. */
class WaveSelector : public juce::Component, private gui::LanguageAware
{
public:
    WaveSelector (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, juce::Colour accent);

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

    static constexpr int kColumns = 5;
    static constexpr int kRows = 2;

private:
    void languageChanged() override { repaint(); }
    juce::Rectangle<float> cell (int i) const noexcept;
    void buildIcons();

    juce::RangedAudioParameter* param;
    juce::Colour accent;
    juce::StringArray items;
    int index = 0;
    std::array<juce::Path, kNumSignals> icons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Short translated note, optionally with a warning triangle. */
class NoteText : public juce::Component, private gui::LanguageAware
{
public:
    NoteText (const juce::String& key, juce::Colour colour, bool warningIcon);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }

    juce::String key;
    juce::Colour colour;
    bool icon;
};

/** Base size 620 x 360, accent amber: power button and warning on the left, signal selector and the controls of the
    chosen signal in the middle, level, channels, input mode and meters on the right. */
class SoundGeneratorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit SoundGeneratorEditor (SoundGeneratorProcessor& processor);
    ~SoundGeneratorEditor() override;

private:
    void timerCallback() override;
    void showControlsFor (int signal);

    SoundGeneratorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelGen, panelSignal, panelOut;
    PowerButton power;
    NoteText warning, noSettings;
    WaveSelector selector;
    gui::OfxKnob freqKnob, freq1Knob, freq2Knob, startKnob, endKnob, timeKnob, rateKnob, levelKnob;
    gui::OfxToggle loopToggle, addInputToggle;
    gui::OfxChoice channelsChoice;
    gui::OfxMeter meterIn, meterOut;
    std::unique_ptr<juce::ParameterAttachment> signalWatch;
};
} // namespace ofx::soundgenerator
