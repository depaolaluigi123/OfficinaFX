// Officina Delay - custom views: the echo preview and the draggable multi-tap timeline.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>

namespace ofx::delay
{
/** Draws the expected repeats (height = level, colour = channel) for the Single and Ping-pong engines. */
class EchoView : public juce::Component, private gui::LanguageAware
{
public:
    explicit EchoView (juce::AudioProcessorValueTreeState& state);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::AudioProcessorValueTreeState& apvts;
};

/** Timeline with one bar per tap (position = time, height = gain). Bars can be dragged: horizontally to
    change the time (taps that are not tempo-synced), vertically to change the gain. */
class TapTimeline : public juce::Component, private gui::LanguageAware
{
public:
    explicit TapTimeline (juce::AudioProcessorValueTreeState& state);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Time shown for a tap, in ms (tempo-synced taps are shown at 120 BPM). */
    double tapTimeMs (int tap) const;
    double getDisplayRangeMs() const;

private:
    void languageChanged() override { repaint(); }
    float xForTime (double ms) const;
    int tapAt (juce::Point<float> p) const;
    void setParam (const juce::String& id, float realValue);

    juce::AudioProcessorValueTreeState& apvts;
    int dragged = -1;
};
} // namespace ofx::delay
