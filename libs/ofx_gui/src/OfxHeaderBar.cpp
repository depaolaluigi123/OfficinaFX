#include <ofx/gui/OfxHeaderBar.h>

#include <ofx/core/ParamHelpers.h>
#include <ofx/gui/Logo.h>
#include <ofx/gui/OfxInfoDialog.h>

namespace ofx::gui
{
using namespace theme;

OfxHeaderBar::OfxHeaderBar (APVTS& state, core::PresetManager& pm, const juce::String& name, juce::Colour a)
    : presets (pm),
      pluginName (name),
      accent (a),
      mono (state, core::suite_ids::mono, "header.mono", a),
      bypass (state, core::suite_ids::bypass, "header.bypass", a)
{
    addAndMakeVisible (previous);
    addAndMakeVisible (next);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (menuButton);
    addAndMakeVisible (mono);
    addAndMakeVisible (bypass);

    previous.onClick = [this] { presets.step (-1); refreshPresetList(); };
    next.onClick = [this] { presets.step (1); refreshPresetList(); };
    saveButton.onClick = [this] { promptSavePreset(); };
    menuButton.onClick = [this] { showMenu(); };

    languageChanged();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            presets.loadPreset (id - 1);
    };

    refreshPresetList();
}

void OfxHeaderBar::languageChanged()
{
    saveButton.setButtonText (tr ("header.save"));
    menuButton.setButtonText (tr ("header.menu"));
    presetBox.setTextWhenNothingSelected (tr ("header.custom"));
    repaint();
}

void OfxHeaderBar::refreshPresetList()
{
    presets.refreshUserPresets();
    presetBox.clear (juce::dontSendNotification);

    const auto names = presets.getAllNames();
    const int numFactory = presets.getNumFactory();
    for (int i = 0; i < names.size(); ++i)
    {
        if (i == numFactory && i > 0)
            presetBox.addSeparator();
        presetBox.addItem (names[i], i + 1);
    }

    const int current = presets.getCurrentIndex();
    if (current >= 0)
        presetBox.setSelectedId (current + 1, juce::dontSendNotification);
    else
        presetBox.setSelectedId (0, juce::dontSendNotification);
}

void OfxHeaderBar::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRect (getLocalBounds());
    g.setColour (border);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    g.setColour (textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("OFFICINAFX", 14, 6, 120, 14, juce::Justification::centredLeft, false);

    g.setColour (accent);
    g.setFont (juce::Font (17.0f, juce::Font::bold));
    // A name longer than the room it has goes on two smaller lines instead of pushing the controls away.
    g.drawFittedText (pluginName, 14, 17, juce::jmax (20, titleWidth), 22, juce::Justification::centredLeft, 2, 0.85f);
}

void OfxHeaderBar::resized()
{
    auto r = getLocalBounds().reduced (8, 7);

    menuButton.setBounds (r.removeFromRight (56));
    r.removeFromRight (8);
    bypass.setBounds (r.removeFromRight (74));
    mono.setBounds (r.removeFromRight (68)); // 28 px of text would not leave a margin in 64

    // Wide editors use the full sizes. Narrow ones (below about 780 px) first lose the empty space after the title,
    // then part of the preset box; the buttons that still do not fit are hidden rather than cut.
    constexpr int kArrow = 22, kGap = 4, kSave = 52, kSaveGap = 8, kEdge = 8, kMinBox = 90;
    r.removeFromRight (r.getWidth() > 552 + kEdge ? 0 : kEdge);
    const int arrows = 2 * (kArrow + kGap), save = kSaveGap + kSave;
    const int minTitle = juce::Font (11.0f, juce::Font::bold).getStringWidth ("OFFICINAFX") + 18;
    const int fullTitle = juce::jmax (juce::Font (17.0f, juce::Font::bold).getStringWidth (pluginName) + 18, minTitle);
    // The full name when it fits next to every control; otherwise the name shrinks (see paint) down to the
    // width of the "OFFICINAFX" label, so the preset box keeps a usable size.
    const int titleNeeded = juce::jlimit (minTitle, fullTitle, r.getWidth() - (kMinBox + arrows + save));
    titleWidth = titleNeeded - 18;

    const int boxAtMinTitle = r.getWidth() - titleNeeded;
    const bool showArrows = boxAtMinTitle >= kMinBox + arrows;
    const bool showSave = boxAtMinTitle >= kMinBox + arrows + save;
    previous.setVisible (showArrows);
    next.setVisible (showArrows);
    saveButton.setVisible (showSave);

    const int buttons = (showArrows ? arrows : 0) + (showSave ? save : 0);
    const int box = juce::jlimit (0, 210, boxAtMinTitle - buttons);
    r.removeFromLeft (juce::jlimit (titleNeeded, juce::jmax (titleNeeded, 230), r.getWidth() - buttons - box));
    if (showArrows)
    {
        previous.setBounds (r.removeFromLeft (kArrow).reduced (3, 4));
        r.removeFromLeft (kGap);
    }
    presetBox.setBounds (r.removeFromLeft (box));
    if (showArrows)
    {
        r.removeFromLeft (kGap);
        next.setBounds (r.removeFromLeft (kArrow).reduced (3, 4));
    }
    if (showSave)
    {
        r.removeFromLeft (kSaveGap);
        saveButton.setBounds (r.removeFromLeft (kSave));
    }
}

void OfxHeaderBar::promptSavePreset()
{
    auto* w = new juce::AlertWindow (tr ("save.title"), tr ("save.prompt"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", presets.getCurrentName());
    w->addButton (tr ("header.save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("save.cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<OfxHeaderBar> safeThis (this);
    w->enterModalState (true,
                        juce::ModalCallbackFunction::create ([safeThis, w] (int result)
                        {
                            if (result == 1 && safeThis != nullptr)
                            {
                                const auto name = w->getTextEditorContents ("name");
                                if (safeThis->presets.saveUserPreset (name))
                                {
                                    applyFolderIcon (safeThis->presets.getUserFolder());
                                    safeThis->refreshPresetList();
                                }
                            }
                        }),
                        true);
}

void OfxHeaderBar::showMenu()
{
    auto& translations = core::Translations::get();
    const bool italian = translations.getLanguage() == Language::Italian;

    juce::PopupMenu languageMenu;
    languageMenu.addItem (10, tr ("language.english"), true, ! italian);
    languageMenu.addItem (11, tr ("language.italian"), true, italian);

    juce::PopupMenu menu;
    menu.addItem (1, tr ("menu.about"));
    menu.addItem (2, tr ("menu.license"));
    menu.addSeparator();
    menu.addItem (3, tr ("menu.presetsFolder"));
    menu.addSubMenu (tr ("menu.language"), languageMenu);

    juce::Component::SafePointer<OfxHeaderBar> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuButton),
                        [safeThis] (int choice)
                        {
                            if (safeThis == nullptr)
                                return;

                            if (choice == 1)
                                showInfoDialog (tr ("about.title") + " - " + safeThis->pluginName, tr ("about.text"),
                                                safeThis->getTopLevelComponent());
                            else if (choice == 2)
                                showInfoDialog (tr ("license.title"), tr ("license.text"), safeThis->getTopLevelComponent());
                            else if (choice == 3)
                            {
                                const auto folder = safeThis->presets.getUserFolder();
                                folder.createDirectory();
                                applyFolderIcon (folder);
                                folder.revealToUser();
                            }
                            else if (choice == 10 || choice == 11)
                                core::Translations::get().setLanguage (choice == 11 ? Language::Italian
                                                                                    : Language::English);
                        });
}
} // namespace ofx::gui
