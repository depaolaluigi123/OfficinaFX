// Officina Reverb - custom displays: decay time versus frequency, and the time structure
// (pre-delay, early reflections, tail).
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>

namespace ofx::reverb
{
/** RT60 as a function of frequency: mid decay, low / high ratios and their crossover frequencies. */
class DecayView : public juce::Component, private gui::LanguageAware
{
public:
    explicit DecayView (juce::AudioProcessorValueTreeState& state);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::AudioProcessorValueTreeState& apvts;
};

/** Level (dB) versus time (log axis): pre-delay, designed early reflections and the decaying tail. */
class TimelineView : public juce::Component, private gui::LanguageAware
{
public:
    explicit TimelineView (juce::AudioProcessorValueTreeState& state);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::AudioProcessorValueTreeState& apvts;
};
} // namespace ofx::reverb
