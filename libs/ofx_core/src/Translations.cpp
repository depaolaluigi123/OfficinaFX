#include <ofx/core/Translations.h>

#include <juce_data_structures/juce_data_structures.h>

namespace ofx::core
{
namespace
{
    // Strings shared by the whole suite (header bar, menu, dialogs).
    const StringEntry kSuiteStrings[] = {
        { "header.save", "Save", "Salva" },
        { "header.menu", "Menu", "Menu" },
        { "header.mono", "Mono", "Mono" },
        { "header.bypass", "Bypass", "Bypass" },
        { "header.custom", "Custom", "Personalizzato" },
        { "menu.about", "About OfficinaFX", "Informazioni su OfficinaFX" },
        { "menu.license", "License (GPLv3)", "Licenza (GPLv3)" },
        { "menu.presetsFolder", "Show user presets folder", "Mostra la cartella dei preset utente" },
        { "menu.language", "Language", "Lingua" },
        { "language.english", "English", "English" },
        { "language.italian", "Italiano", "Italiano" },
        { "button.ok", "OK", "OK" },
        { "about.title", "About", "Informazioni" },
        { "about.text",
          "OfficinaFX is a free and open-source audio effects suite.\nAll DSP code and artwork were written from scratch.",
          "OfficinaFX \xc3\xa8 una suite di effetti audio libera e open source.\nTutto il codice DSP e la grafica sono stati scritti da zero." },
        { "license.title", "License", "Licenza" },
        { "license.text",
          "Copyright (C) 2026 Luigi De Paola\n\nOfficinaFX is free software: you can redistribute it and/or modify it under "
          "the terms of the GNU General Public License as published by the Free Software Foundation, version 3 of "
          "the License.\n\nIt is distributed WITHOUT ANY "
          "WARRANTY. See https://www.gnu.org/licenses/gpl-3.0.html",
          "Copyright (C) 2026 Luigi De Paola\n\nOfficinaFX \xc3\xa8 software libero: puoi ridistribuirlo e/o modificarlo secondo "
          "i termini della GNU General Public License pubblicata dalla Free Software Foundation, versione 3 della "
          "licenza.\n\n\xc3\x88 distribuito SENZA ALCUNA "
          "GARANZIA. Vedi https://www.gnu.org/licenses/gpl-3.0.html" },
        { "save.title", "Save preset", "Salva preset" },
        { "save.prompt", "Preset name:", "Nome del preset:" },
        { "save.cancel", "Cancel", "Annulla" },

        // Choice items common to several plugins ("choice.<English item>"). A plugin can override any of them.
        { "choice.Off", "Off", "Spento" },
        { "choice.On", "On", "Acceso" },
        { "choice.Stereo", "Stereo", "Stereo" },
        { "choice.Mid", "Mid", "Centro" },
        { "choice.Side", "Side", "Laterale" },
        { "choice.Low-pass", "Low-pass", "Passa-basso" },
        { "choice.High-pass", "High-pass", "Passa-alto" },
        { "choice.Band-pass", "Band-pass", "Passa-banda" },
        { "choice.Notch", "Notch", "Elimina-banda" },
        { "choice.Peak", "Peak", "Picco" },
        { "choice.Low shelf", "Low shelf", "Shelf basso" },
        { "choice.High shelf", "High shelf", "Shelf alto" },
        { "choice.Left", "Left", "Sinistro" },
        { "choice.Right", "Right", "Destro" },
        { "choice.Sine", "Sine", "Sinusoide" },
        { "choice.Triangle", "Triangle", "Triangolare" },
        { "choice.Saw up", "Saw up", "Dente di sega su" },
        { "choice.Saw down", "Saw down", "Dente di sega gi\xc3\xb9" },
        { "choice.Square", "Square", "Quadra" },
        { "choice.Sample & hold", "Sample & hold", "Sample & hold" },
        { "choice.Smooth random", "Smooth random", "Casuale morbida" },
        { "choice.Free", "Free", "Libero" },
        { "choice.Sync", "Sync", "Sincronizzato" },
        { "choice.Low", "Low", "Bassa" },
        { "choice.Medium", "Medium", "Media" },
        { "choice.High", "High", "Alta" },
        { "choice.Max", "Max", "Massima" },

        // Shared component strings (ofx_gui)
        { "gui.bypassBand", "Bypass", "Bypass" },
        { "gui.solo", "Solo", "Solo" },
        { "gui.mute", "Mute", "Muto" },
        { "gui.corr", "Correlation", "Correlazione" },
        { "gui.momentary", "Momentary", "Momentaneo" },
        { "gui.shortTerm", "Short-term", "Breve termine" },
        { "gui.integrated", "Integrated", "Integrato" },
        { "gui.range", "Range", "Gamma" },
        { "gui.truePeak", "True peak", "Picco reale" },
        { "gui.reset", "Reset", "Azzera" },
        { "gui.browse", "Browse...", "Sfoglia..." },
        { "gui.noFile", "No file loaded", "Nessun file caricato" },
        { "gui.chooseFile", "Choose an audio file", "Scegli un file audio" },
        { "gui.chooseAnyFile", "Choose a file", "Scegli un file" },
        { "gui.fileUnsupported", "File type not supported", "Tipo di file non supportato" },
        { "gui.fileMissing", "File not found", "File non trovato" },
        { "gui.fileInvalid", "Cannot load this file", "Impossibile caricare il file" },
        { "gui.reduction", "GR", "GR" },
    };
} // namespace

Translations::Translations()
{
    registerStrings (kSuiteStrings, std::size (kSuiteStrings));
}

void Translations::initialise (const juce::String& name)
{
    if (pluginName.isNotEmpty() || name.isEmpty())
        return;

    pluginName = name;
    juce::PropertiesFile::Options options;
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    juce::PropertiesFile settings (getSettingsFile(), options);
    language = settings.getValue ("language", "en") == "it" ? Language::Italian : Language::English;
}

Translations& Translations::get()
{
    static Translations instance;
    return instance;
}

juce::File Translations::getSettingsFile() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("OfficinaFX")
        .getChildFile (pluginName)
        .getChildFile ("settings.xml");
}

void Translations::registerStrings (const StringEntry* entries, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        table[entries[i].key] = { juce::String::fromUTF8 (entries[i].en), juce::String::fromUTF8 (entries[i].it) };
}

juce::String Translations::text (const juce::String& key, Language lang) const
{
    const auto it = table.find (key);
    if (it == table.end())
        return key;
    return lang == Language::Italian ? it->second.it : it->second.en;
}

juce::String Translations::translate (const juce::String& key) const
{
    return text (key, language);
}

bool Translations::contains (const juce::String& key) const
{
    return table.find (key) != table.end();
}

juce::StringArray Translations::getAllKeys() const
{
    juce::StringArray keys;
    for (const auto& kv : table)
        keys.add (kv.first);
    return keys;
}

void Translations::setLanguage (Language newLanguage, bool persist)
{
    if (persist && pluginName.isNotEmpty())
    {
        auto file = getSettingsFile();
        file.getParentDirectory().createDirectory();
        juce::PropertiesFile::Options options;
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        juce::PropertiesFile settings (file, options);
        settings.setValue ("language", newLanguage == Language::Italian ? "it" : "en");
        settings.saveIfNeeded();
    }

    if (newLanguage == language)
        return;

    language = newLanguage;
    sendSynchronousChangeMessage();
}
} // namespace ofx::core
