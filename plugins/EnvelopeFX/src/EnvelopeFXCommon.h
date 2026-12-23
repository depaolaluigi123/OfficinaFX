// Officina EnvelopeFX - small helpers private to this plugin (limiters, DC blocker, tempo-sync choices). GPLv3.
#pragma once

#include <ofx/core/ParamHelpers.h>
#include <ofx/core/Translations.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/TempoSync.h>

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <string>
#include <vector>

namespace ofx::envelopefx::util
{
/** Last-resort output protection: linear up to |x| = 8, ceiling +-16. */
inline double safetyClip (double x) noexcept
{
    const double a = std::abs (x);
    if (a <= 8.0)
        return x;
    const double y = 8.0 + 8.0 * std::tanh ((a - 8.0) / 8.0);
    return x < 0.0 ? -y : y;
}

inline double finiteOrZero (double x) noexcept
{
    return std::isfinite (x) ? x : 0.0;
}

inline core::TextFn unitText (int decimals, const char* unit)
{
    const std::string u = unit;
    return [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; };
}

/** Transparent below |x| = 1, then bends smoothly towards a hard ceiling of +-4. Used in the feedback path. */
inline double softLimit (double x) noexcept
{
    const double a = std::abs (x);
    if (a <= 1.0)
        return x;
    const double y = 1.0 + 3.0 * std::tanh ((a - 1.0) / 3.0);
    return x < 0.0 ? -y : y;
}

/** First-order DC blocker (about 15 Hz corner). */
struct DcBlocker
{
    void prepare (double fs) noexcept
    {
        r = std::exp (-dsp::kTwoPi * 15.0 / fs);
        reset();
    }
    void reset() noexcept { x1 = y1 = 0.0; }
    double process (double x) noexcept
    {
        const double y = x - x1 + r * y1;
        x1 = x;
        y1 = dsp::flushTiny (y);
        return y;
    }
    double r = 0.999, x1 = 0.0, y1 = 0.0;
};

// ------------------------------------------------------------------------------ tempo-sync choice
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

/** Length in quarter-note beats of a sync choice (0 = Off). */
inline double syncBeats (int choice) noexcept
{
    return choice <= 0 ? 0.0 : dsp::syncedBeats ((choice - 1) / 3, (choice - 1) % 3);
}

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
} // namespace ofx::envelopefx::util
