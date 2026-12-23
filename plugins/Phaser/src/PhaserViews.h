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
} // namespace ofx::phaser
