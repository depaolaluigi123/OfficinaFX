// Tempo-sync choice: "Off" (free) then every note value straight, dotted and triplet.
#pragma once

#include <ofx/core/Translations.h>
#include <ofx/dsp/TempoSync.h>

#include <deque>
#include <string>
#include <vector>

namespace ofx::shimmer::sync
{
inline const char* name (int d, bool italian) noexcept
{
    static const char* en[dsp::kNumNoteDivisions] = { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1/1", "2 bars", "4 bars", "8 bars" };
    static const char* it[dsp::kNumNoteDivisions] = { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1/1", "2 battute", "4 battute", "8 battute" };
    return (italian ? it : en)[d];
}

inline juce::StringArray choices()
{
    juce::StringArray a { "Off" };
    for (int d = 0; d < dsp::kNumNoteDivisions; ++d)
        for (const char* m : { "", " dotted", " triplet" })
            a.add (juce::String (name (d, false)) + m);
    return a;
}

/** Quarter-note beats of a choice (0 = Off). */
inline double beats (int choice) noexcept
{
    return choice <= 0 ? 0.0 : dsp::syncedBeats ((choice - 1) / 3, (choice - 1) % 3);
}

inline void registerStrings()
{
    static std::deque<std::string> text;
    static std::vector<StringEntry> entries;
    if (! entries.empty())
        return;
    static const char* modEn[3] = { "", " dotted", " triplet" };
    static const char* modIt[3] = { "", " puntato", " terzina" };
    for (int d = 0; d < dsp::kNumNoteDivisions; ++d)
        for (int m = 0; m < 3; ++m)
        {
            const std::string en = std::string (name (d, false)) + modEn[m];
            text.push_back ("choice." + en);
            const char* key = text.back().c_str();
            text.push_back (en);
            const char* e = text.back().c_str();
            text.push_back (std::string (name (d, true)) + modIt[m]);
            entries.push_back ({ key, e, text.back().c_str() });
        }
    core::Translations::get().registerStrings (entries.data(), entries.size());
}
} // namespace ofx::shimmer::sync
