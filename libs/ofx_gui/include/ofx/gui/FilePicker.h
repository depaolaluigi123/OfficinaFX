// OfficinaFX - audio file chooser (button + file name + drag and drop). GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>

#include <functional>
#include <memory>

namespace ofx::gui
{
/** Shows the current file name and opens a native chooser when clicked; also accepts a file dropped
    on it. Used by Impulse Response Player to load impulse responses. The component never reads the audio: the
    plugin does that in onFileChosen (on the message thread, then hands the data to the audio thread).

        picker.onFileChosen = [this] (const juce::File& f) { processor.loadImpulseResponse (f); };
        picker.setFile (processor.getImpulseResponseFile());   // after restoring a state */
class FilePicker : public juce::Component,
                   public juce::FileDragAndDropTarget,
                   public juce::SettableTooltipClient,
                   private juce::Timer,
                   private LanguageAware
{
public:
    explicit FilePicker (juce::Colour accent = theme::copper);

    void setFile (const juce::File& file, bool notify = false);
    juce::File getFile() const { return file; }

    /** Semicolon separated wildcards of the chooser (default: wav, aiff, flac, ogg). */
    void setWildcard (const juce::String& wildcards) { wildcard = wildcards; }

    std::function<void (const juce::File&)> onFileChosen;

    /** Restricts the picker to these extensions (without dot): chooser wildcard, drag and drop and a check after the
        native dialog (a wrong file is not loaded and "File type not supported" shows for a moment). The tooltip then
        shows the full path (the editor needs a juce::TooltipWindow). */
    void setExtensions (const juce::StringArray& extensions);
    /** Draws an "x" at the right while a file is set; clicking it empties the picker and calls onFileCleared. */
    void setClearable (bool shouldBeClearable);
    std::function<void()> onFileCleared;

    /** Why the current file is not in use, shown next to its name. setFile() resets it. */
    enum class Problem { None, Missing, Invalid };
    void setProblem (Problem newProblem);

    /** True if a file with this name can be picked. */
    bool accepts (const juce::File& f) const;
    /** What a choice in the dialog or a drop does: the file is taken and onFileChosen called, unless its type is wrong. */
    void offerFile (const juce::File& f);
    /** What the "x" does. */
    void clearFile();
    /** Area of the "x" (empty when it is not shown). */
    juce::Rectangle<int> getClearArea() const;

    /** True for the audio extensions the default wildcard accepts. */
    static bool isAudioFile (const juce::File& f);

    /** Text shown for a file ("No file loaded" when empty). */
    juce::String getDisplayText() const;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void languageChanged() override { repaint(); }
    void timerCallback() override;
    void browse();

    juce::StringArray extensions;
    bool clearable = false, showUnsupported = false;
    Problem problem = Problem::None;

    juce::Colour accent;
    juce::File file;
    juce::String wildcard { "*.wav;*.aif;*.aiff;*.flac;*.ogg" };
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace ofx::gui
