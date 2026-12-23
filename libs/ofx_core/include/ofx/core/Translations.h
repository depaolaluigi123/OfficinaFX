// OfficinaFX - UI translation table (English default, Italian). GPLv3.
#pragma once

#include <juce_events/juce_events.h>
#include <juce_core/juce_core.h>

#include <map>

namespace ofx
{
enum class Language
{
    English = 0,
    Italian = 1
};

/** One row of a translation table. Strings are UTF-8. */
struct StringEntry
{
    const char* key;
    const char* en;
    const char* it;
};

namespace core
{
    /** Global (per process) translation table and current language. Message thread only.
        The chosen language is per plugin (see initialise()). Listeners are told synchronously when the language changes. */
    class Translations : public juce::ChangeBroadcaster
    {
    public:
        static Translations& get();

        /** Adds (or replaces) entries; plugins call this with their own keys. */
        void registerStrings (const StringEntry* entries, size_t count);

        /** Same, for a constant array:  `const StringEntry kStrings[] = {...}; registerStrings (kStrings);` */
        template <size_t N>
        void registerStrings (const StringEntry (&entries)[N])
        {
            registerStrings (entries, N);
        }

        /** Text in the current language; the key itself if unknown. */
        juce::String translate (const juce::String& key) const;
        juce::String text (const juce::String& key, Language language) const;
        bool contains (const juce::String& key) const;
        juce::StringArray getAllKeys() const;

        Language getLanguage() const noexcept { return language; }

        /** Changes the language, optionally stores it in the settings file, notifies listeners. */
        void setLanguage (Language newLanguage, bool persist = true);

        /** Binds the table to one plugin: the language is read from, and stored in,
            <app data>/OfficinaFX/<pluginName>/settings.xml. Each plugin binary has its own
            table, so a language change never affects other plugins of the suite.
            Safe to call repeatedly; only the first call has an effect. */
        void initialise (const juce::String& pluginName);

        juce::File getSettingsFile() const;

    private:
        Translations();

        struct Row
        {
            juce::String en, it;
        };

        std::map<juce::String, Row> table;
        Language language = Language::English;
        juce::String pluginName;
    };
} // namespace core

/** Translate a GUI string key into the current language. */
inline juce::String tr (const juce::String& key)
{
    return core::Translations::get().translate (key);
}
} // namespace ofx
