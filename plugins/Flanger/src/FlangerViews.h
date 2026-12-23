// Officina Flanger - comb response display.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>

namespace ofx::flanger
{
/** Magnitude response of the comb at the centre delay (bright curve) and at both ends of the sweep (faint). */
class CombView : public juce::Component, private gui::LanguageAware
{
public:
    explicit CombView (juce::AudioProcessorValueTreeState& state);
    void paint (juce::Graphics&) override;

    /** Magnitude (dB) of the left channel at `hz` for a given delay in samples at 48 kHz. */
    static double responseDb (double hz, double delayMs, double feedback, double mix, bool invert, bool tape,
                              double centreMs);

private:
    void languageChanged() override { repaint(); }
    juce::AudioProcessorValueTreeState& apvts;
};
} // namespace ofx::flanger