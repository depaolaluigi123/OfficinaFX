// Officina Moving Sound Source - path view: draws the source path and the moving dot; the start / end handles can be dragged.
#pragma once

#include "MovingSoundSourceProcessor.h"

#include <ofx/gui/Theme.h>

namespace ofx::movingsoundsource
{
class PathView : public juce::Component
{
public:
    PathView (MovingSoundSourceProcessor& p, juce::Colour accentColour);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    static constexpr float kRange = 1.25f; // world units shown on each side of the listener
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (6.0f); }
    juce::Point<float> toPixel (double x, double y) const;
    juce::Point<float> toWorld (juce::Point<float> px) const;
    float get (const char* id) const { return proc.getState().getRawParameterValue (id)->load(); }
    void setParam (const char* id, float v);

    MovingSoundSourceProcessor& proc;
    juce::Colour accent;
    int dragging = -1; // 0 = start handle, 1 = end handle
};
} // namespace ofx::movingsoundsource
