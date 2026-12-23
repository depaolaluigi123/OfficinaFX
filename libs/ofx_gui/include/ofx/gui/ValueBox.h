// OfficinaFX - compact numeric field bound to a parameter. GPLv3.
#pragma once

#include <ofx/gui/Theme.h>
#include <ofx/gui/ValueEntry.h>

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace ofx::gui
{
/** Small box that shows a value: drag up/down to change it (Ctrl or Shift = fine), wheel, right click
    to type it, double click for the default. */
class ValueBox : public juce::Component
{
public:
    struct Look
    {
        juce::Colour fill = theme::panelRaised, outline = theme::border, text = theme::text, accent = theme::copper;
        float fontSize = 11.0f;
    };

    ValueBox (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, Look look);

    /** Text shown for a real value (default: the text of the parameter). */
    std::function<juce::String (float)> format;
    /** Maps the stored value to the one in force; used when the parameter has an "Auto" position, so
        that a drag starts from the value the user sees. */
    std::function<float (float)> effective;

    /** Lowest normalised position reached by dragging or with the wheel: keeps them off an "Auto" position. */
    float lowestDrag = 0.0f;

    float getValue() const noexcept { return value; }
    void applyText (const juce::String& typed);
    ValueEntry& getEntry() noexcept { return entry; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float shownValue() const { return effective ? effective (value) : value; }
    juce::String shownText() const;
    void openEntry();

    juce::RangedAudioParameter* param;
    Look look;
    float value = 0.0f, dragNorm = 0.0f, lastY = 0.0f;
    bool rightPress = false, dragging = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    ValueEntry entry;
};
} // namespace ofx::gui
