// OfficinaFX - typing the exact value of a control (right click). GPLv3.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace ofx::gui
{
/** Small text field shown over a control. Enter confirms; Esc, a click elsewhere or losing the
    keyboard focus cancel. The owner keeps it as a member, so it disappears with the control. */
class ValueEntry : private juce::MouseListener
{
public:
    ValueEntry() = default;
    ~ValueEntry() override;

    /** Shows the field centred on `area` (in the coordinates of `target`), with `text` selected. */
    void open (juce::Component& target, juce::Rectangle<int> area, const juce::String& text, juce::Colour accent,
               std::function<void (const juce::String&)> onConfirm);
    void close();
    bool isOpen() const noexcept { return opened; }
    juce::TextEditor* getEditor() noexcept { return editor.get(); }

    /** Trims the typed text and accepts a decimal comma ("3,5"). */
    static juce::String clean (const juce::String& typed);
    /** False for text that is neither a number nor exactly what the control shows for the value
        read from it (such as "Off"): it must be ignored instead of becoming 0. */
    static bool isMeaningful (const juce::String& typed, const juce::String& shownForValue);

private:
    void confirm();
    void mouseDown (const juce::MouseEvent&) override;

    std::unique_ptr<juce::TextEditor> editor;
    std::function<void (const juce::String&)> callback;
    bool opened = false;
};

/** juce::Slider whose value can be typed after a right click. */
class ValueSlider : public juce::Slider
{
public:
    /** Opens the text field (what the right click does). */
    void openEntry();
    /** Sets the value from a typed text, as one gesture for the host. Meaningless text is ignored. */
    void applyText (const juce::String& typed);
    ValueEntry& getEntry() noexcept { return entry; }

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    ValueEntry entry;
    bool rightPress = false;
};
} // namespace ofx::gui
