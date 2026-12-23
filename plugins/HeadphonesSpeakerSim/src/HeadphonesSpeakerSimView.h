// Officina Headphones Speaker Sim - top view of the listener and the two speakers (drag a speaker to set angle and distance).
#pragma once

#include <ofx/gui/LanguageAware.h>

#include <juce_audio_processors/juce_audio_processors.h>

namespace ofx::headphonesspeakersim
{
class HeadphonesSpeakerSimView : public juce::Component, private juce::Timer, private gui::LanguageAware
{
public:
    HeadphonesSpeakerSimView (juce::AudioProcessorValueTreeState& state, juce::Colour accent);
    ~HeadphonesSpeakerSimView() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    /** Geometry used by paint and mouse: head position and pixels per metre for a component of this size. */
    struct Layout
    {
        float cx, cy, pixelsPerMetre;
    };
    static Layout layoutFor (int width, int height) noexcept;

    /** Position of the left speaker (pixels) for an angle (degrees) and a distance (metres). */
    static juce::Point<float> speakerPosition (const Layout& l, double angleDeg, double distance, bool left) noexcept;

    /** Angle (20..90) and distance (0.5..4) for a mouse position. */
    static void anglesFromPoint (const Layout& l, juce::Point<float> p, double& angleDeg, double& distance) noexcept;

private:
    void timerCallback() override;
    void languageChanged() override { repaint(); }
    double get (juce::RangedAudioParameter* p) const;
    void set (juce::RangedAudioParameter* p, double realValue);

    juce::RangedAudioParameter* pAngle;
    juce::RangedAudioParameter* pDistance;
    juce::RangedAudioParameter* pRoom;
    juce::RangedAudioParameter* pHead;
    juce::Colour accent;
    bool dragging = false;
    double lastAngle = -1.0, lastDistance = -1.0, lastRoom = -1.0, lastHead = -1.0;
};

/** A one-line reminder in a rounded frame. */
class HeadphonesSpeakerSimBanner : public juce::Component, private gui::LanguageAware
{
public:
    explicit HeadphonesSpeakerSimBanner (juce::Colour c) : accent (c) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::Colour accent;
};
} // namespace ofx::headphonesspeakersim
