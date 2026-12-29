// Officina Delay - custom views: the echo preview, the draggable multi-tap timeline and the machine view.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>

namespace ofx::delay
{
class DelayProcessor;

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
/** Animated tape transport or magnetic drum (Tape and Drum engines): record head, playback heads and the
    recorded signal travelling past them. The editor repaints it at 30 Hz. */
class MachineView : public juce::Component, private gui::LanguageAware
{
public:
    explicit MachineView (DelayProcessor& processor);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    void paintTape (juce::Graphics&, float phase, int heads, double timeMs);
    void paintDrum (juce::Graphics&, float phase, int heads, double timeMs);
    void paintOilCan (juce::Graphics&, float phase, int heads, double timeMs);
    float levelAt (float age) const;   ///< recorded level `age` turns after the record head
    bool headOn (int head) const;      ///< head 0 .. 3
    float headVolume (int head) const; ///< tape and drum, 0 .. 1

    DelayProcessor& proc;
};
} // namespace ofx::delay
