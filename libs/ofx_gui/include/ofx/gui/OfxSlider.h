// OfficinaFX - labelled horizontal slider bound to a parameter. GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxLookAndFeel.h>
#include <ofx/gui/Theme.h>
#include <ofx/gui/ValueEntry.h>

#include <juce_audio_processors/juce_audio_processors.h>

namespace ofx::gui
{
/** Horizontal slider with a caption and the value text at its right. Same behaviours as OfxKnob:
    double click = default value, Ctrl+drag = fine, right click = type the value. The track, fill
    and thumb are painted by the slider's own look and feel, not by the global one. */
class OfxSlider : public juce::Component, private LanguageAware
{
public:
    enum class LabelPosition
    {
        Left,  ///< caption on the left of the track (its width is set by setLabelWidth)
        Above  ///< caption on a line above the track
    };

    OfxSlider (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& labelKey,
               juce::Colour accent, LabelPosition position = LabelPosition::Left);
    ~OfxSlider() override;

    void resized() override;
    void setLabelWidth (int pixels);
    juce::Slider& getSlider() noexcept { return slider; }

private:
    class Look : public OfxLookAndFeel
    {
    public:
        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                               float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle,
                               juce::Slider&) override;
        int getSliderThumbRadius (juce::Slider&) override { return 7; }
    };

    void languageChanged() override { label.setText (tr (labelKey), juce::dontSendNotification); }

    LabelPosition labelPosition;
    int labelWidth = 150;
    juce::String labelKey;
    Look look;
    juce::Label label;
    ValueSlider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};
} // namespace ofx::gui
