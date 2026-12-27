// Officina Phaser - response display.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>

namespace ofx::phaser
{
/** Magnitude of the dry + allpass-chain mix (feedback ignored) at both ends of the sweep and in the middle. */
class NotchView : public juce::Component, private gui::LanguageAware
{
public:
    explicit NotchView (juce::AudioProcessorValueTreeState& state);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::AudioProcessorValueTreeState& apvts;
};
/** Two buttons side by side for a choice parameter with two items. */
class TwoWaySwitch : public juce::Component, private gui::LanguageAware
{
public:
    TwoWaySwitch (juce::AudioProcessorValueTreeState& state, const char* id, juce::Colour accent);
    void resized() override;

private:
    void languageChanged() override;
    juce::StringArray items;
    juce::TextButton button[2];
    std::unique_ptr<juce::ParameterAttachment> attachment;
};
} // namespace ofx::phaser
