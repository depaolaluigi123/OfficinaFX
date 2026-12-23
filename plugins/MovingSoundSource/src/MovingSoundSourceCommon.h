// Officina Moving Sound Source - small helpers private to this plugin (limiters, pan law, tempo-sync choices, path geometry). GPLv3.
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

namespace ofx::movingsoundsource::util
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

/** Balance pan law with unity gain at the centre (pan -1 .. +1). */
inline void panGains (double pan, double& left, double& right) noexcept
{
    const double a = (std::clamp (pan, -1.0, 1.0) + 1.0) * dsp::kPi * 0.25;
    left = 1.4142135623730951 * std::cos (a);
    right = 1.4142135623730951 * std::sin (a);
}

inline core::TextFn unitText (int decimals, const char* unit)
{
    const std::string u = unit;
    return [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; };
}

/** The source path on the X/Y plane; the listener sits at the origin. A positive `bend` bows the path to the left of
    its direction of travel. World units are mapped to metres by the `scale` parameter. */
struct Path
{
    double sx = -1.0, sy = 0.3, ex = 1.0, ey = 0.3, bend = 0.0;

    void at (double u, double& x, double& y) const noexcept
    {
        const double dx = ex - sx, dy = ey - sy;
        const double off = bend * 2.0 * u * (1.0 - u); // 0.5 * 4u(1-u)
        x = sx + dx * u - dy * off;
        y = sy + dy * u + dx * off;
    }

    /** Parameter of the point closest to the listener (coarse search, then refinement). */
    double closestU() const noexcept
    {
        double best = 0.5, bestD = 1.0e30;
        for (int i = 0; i <= 256; ++i)
        {
            double x, y;
            const double u = i / 256.0;
            at (u, x, y);
            const double d = x * x + y * y;
            if (d < bestD)
            {
                bestD = d;
                best = u;
            }
        }
        return best;
    }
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
} // namespace ofx::movingsoundsource::util
