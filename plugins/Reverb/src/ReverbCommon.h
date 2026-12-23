// Officina Reverb - small helpers private to this plugin (value text, tempo-sync choices).
#pragma once

#include <ofx/core/ParamHelpers.h>
#include <ofx/core/Translations.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/TempoSync.h>

#include <juce_core/juce_core.h>

#include <algorithm>
#include <deque>
#include <string>
#include <vector>

namespace ofx::reverb::util
{
/** Value text with a unit suffix ("35 %"). */
inline core::TextFn unitText (int decimals, const char* unit)
{
    const std::string u = unit;
    return [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; };
}

/** Level in dB where the lowest value means "off". */
inline core::TextFn dbOffText (float offBelow)
{
    return [offBelow] (float v, int) { return v <= offBelow ? juce::String ("Off") : juce::String (v, 1) + " dB"; };
}

inline core::TextFn secondsText()
{
    return [] (float v, int)
    {
        if (v >= 10.0f)
            return juce::String (v, 1) + " s";
        return juce::String (v, 2) + " s";
    };
}

inline core::ParseFn parseSeconds()
{
    return [] (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        const float v = s.getFloatValue();
        return s.endsWith ("ms") ? v * 0.001f : v;
    };
}

inline core::TextFn ratioText()
{
    return [] (float v, int) { return "x" + juce::String (v, 2); };
}

inline core::ParseFn parseRatio()
{
    return [] (const juce::String& t) { return t.trim().trimCharactersAtStart ("xX*").getFloatValue(); };
}

// ------------------------------------------------------------------------------------------------ tempo sync
inline constexpr int kNumSyncChoices = 1 + dsp::kNumNoteDivisions * 3;

inline const char* syncDivisionName (int d) noexcept
{
    static const char* names[dsp::kNumNoteDivisions] = { "1/64", "1/32", "1/16", "1/8", "1/4",
                                                          "1/2",  "1/1",  "2 bars", "4 bars", "8 bars" };
    return names[std::clamp (d, 0, dsp::kNumNoteDivisions - 1)];
}

inline const char* syncDivisionNameIt (int d) noexcept
{
    static const char* names[dsp::kNumNoteDivisions] = { "1/64", "1/32", "1/16", "1/8", "1/4",
                                                          "1/2",  "1/1",  "2 battute", "4 battute", "8 battute" };
    return names[std::clamp (d, 0, dsp::kNumNoteDivisions - 1)];
}

/** Item 0 = "Off" (milliseconds), then every note value straight, dotted, triplet. */
inline juce::StringArray syncChoices()
{
    juce::StringArray a;
    a.add ("Off");
    for (int d = 0; d < dsp::kNumNoteDivisions; ++d)
    {
        a.add (syncDivisionName (d));
        a.add (juce::String (syncDivisionName (d)) + " dotted");
        a.add (juce::String (syncDivisionName (d)) + " triplet");
    }
    return a;
}

inline double syncBeats (int choice) noexcept
{
    return choice <= 0 ? 0.0 : dsp::syncedBeats ((choice - 1) / 3, (choice - 1) % 3);
}

/** Registers the "choice.<item>" translation keys of syncChoices() (idempotent). */
inline void registerSyncStrings()
{
    static std::deque<std::string> storage;
    static std::vector<StringEntry> entries;
    if (! entries.empty())
        return;
    for (int d = 0; d < dsp::kNumNoteDivisions; ++d)
    {
        const std::string en = syncDivisionName (d), it = syncDivisionNameIt (d);
        const char* modEn[3] = { "", " dotted", " triplet" };
        const char* modIt[3] = { "", " puntato", " terzina" };
        for (int m = 0; m < 3; ++m)
        {
            storage.push_back ("choice." + en + modEn[m]);
            storage.push_back (en + modEn[m]);
            storage.push_back (it + modIt[m]);
            const auto& k = storage[storage.size() - 3];
            const auto& e = storage[storage.size() - 2];
            const auto& i = storage[storage.size() - 1];
            entries.push_back ({ k.c_str(), e.c_str(), i.c_str() });
        }
    }
    core::Translations::get().registerStrings (entries.data(), entries.size());
}
} // namespace ofx::reverb::util
