#include <ofx/gui/FilePicker.h>

#include <juce_audio_formats/juce_audio_formats.h>

namespace ofx::gui
{
using namespace theme;

FilePicker::FilePicker (juce::Colour a) : accent (a)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
}

bool FilePicker::isAudioFile (const juce::File& f)
{
    const auto ext = f.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".ogg";
}

juce::String FilePicker::getDisplayText() const
{
    return file == juce::File() ? tr ("gui.noFile") : file.getFileName();
}

void FilePicker::setFile (const juce::File& f, bool notify)
{
    file = f;
    repaint();
    if (notify && onFileChosen && file != juce::File())
        onFileChosen (file);
}

void FilePicker::browse()
{
    const auto start = file != juce::File() ? file.getParentDirectory()
                                            : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> (tr ("gui.chooseFile"), start, wildcard);
    juce::Component::SafePointer<FilePicker> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self] (const juce::FileChooser& fc)
                          {
                              if (self == nullptr)
                                  return;
                              const auto result = fc.getResult();
                              if (result != juce::File())
                                  self->setFile (result, true);
                          });
}

void FilePicker::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && ! e.mods.isPopupMenu())
        browse();
}

bool FilePicker::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (isAudioFile (juce::File (f)))
            return true;
    return false;
}

void FilePicker::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        if (isAudioFile (juce::File (f)))
        {
            setFile (juce::File (f), true);
            return;
        }
}

void FilePicker::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (isMouseOver() ? accent : border);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    auto inner = getLocalBounds().reduced (8, 0);
    g.setColour (accent);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const auto browseText = tr ("gui.browse");
    const int browseW = juce::jmin (inner.getWidth() / 2, 12 + (int) g.getCurrentFont().getStringWidthFloat (browseText));
    g.drawText (browseText, inner.removeFromRight (browseW), juce::Justification::centredRight, false);
    g.setColour (file == juce::File() ? textDim : text);
    g.setFont (juce::Font (12.0f));
    g.drawText (getDisplayText(), inner, juce::Justification::centredLeft, true);
}
} // namespace ofx::gui
