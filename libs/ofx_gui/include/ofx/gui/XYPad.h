// OfficinaFX - two-parameter XY pad. GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/Theme.h>

#include <functional>
#include <memory>

namespace ofx::gui
{
/** Square pad controlling two normalised values (x: left to right, y: bottom to top, both 0..1).
    Use it standalone with onChange, or bind it to two parameters with attach(), which also wraps
    the mouse interaction in begin/end change gestures for DAW automation. Double click resets to
    the defaults, Ctrl/Cmd+drag moves in fine steps. Axis captions are translation keys. */
class XYPad : public juce::Component, private LanguageAware
{
public:
    explicit XYPad (juce::Colour accent = theme::copper);

    void setValues (float x, float y, bool notify = false);
    float getX() const noexcept { return xValue; }
    float getY() const noexcept { return yValue; }
    void setDefaults (float x, float y) noexcept { defaultX = x; defaultY = y; }

    /** Optional axis captions (ofx::tr keys, empty = none). */
    void setAxisKeys (const juce::String& xKey, const juce::String& yKey);

    /** Binds the pad to two parameters of the processor's value tree. */
    void attach (APVTS& state, const juce::String& xParamId, const juce::String& yParamId);

    std::function<void (float, float)> onChange; ///< normalised x, y
    std::function<void (bool)> onGesture;        ///< true = begin, false = end

    /** Maps a position inside `area` to normalised (x, y). */
    static juce::Point<float> valuesFromPosition (juce::Point<float> p, juce::Rectangle<float> area) noexcept;
    juce::Rectangle<float> getPadArea() const;
    juce::Point<float> getKnobPosition() const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void languageChanged() override { repaint(); }
    void applyFromMouse (const juce::MouseEvent&);

    juce::Colour accent;
    juce::String xKey, yKey;
    float xValue = 0.5f, yValue = 0.5f, defaultX = 0.5f, defaultY = 0.5f;
    juce::Point<float> dragStartValues;
    juce::RangedAudioParameter* xParam = nullptr;
    juce::RangedAudioParameter* yParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> xAttachment, yAttachment;
    bool inGesture = false;
};
} // namespace ofx::gui
