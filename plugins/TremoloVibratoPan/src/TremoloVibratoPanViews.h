// Officina Tremolo Vibrato Pan - LFO display.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>

namespace ofx::tremolovibratopan
{
/** Two cycles of the LFO shape with the three modulation curves (AM gain, FM pitch, pan position). */
class LfoView : public juce::Component, private gui::LanguageAware
{
public:
    explicit LfoView (juce::AudioProcessorValueTreeState& state);
    void paint (juce::Graphics&) override;

    /** Shape value (-1..1) at cycle position `x` (any real); the random shapes use a fixed illustrative pattern. */
    static double shapeAt (int waveform, double x) noexcept;

private:
    void languageChanged() override { repaint(); }
    juce::AudioProcessorValueTreeState& apvts;
};
} // namespace ofx::tremolovibratopan
