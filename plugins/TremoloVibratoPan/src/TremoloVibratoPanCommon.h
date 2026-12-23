// Officina Tremolo Vibrato Pan - small DSP/UI helpers private to this plugin (limiter, DC blocker, tempo-sync choices). GPLv3.
#pragma once

#include <ofx/core/ParamHelpers.h>
#include <ofx/core/Translations.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/TempoSync.h>

#include <juce_core/juce_core.h>

#include <cmath>
#include <deque>
#include <string>
#include <vector>

namespace ofx::tremolovibratopan::util
{
/** Transparent below |x| = 1, then bends smoothly towards a hard ceiling of +-4. Used in every feedback path. */
inline double softLimit (double x) noexcept
{
    const double a = std::abs (x);
    if (a <= 1.0)
        return x;
    const double y = 1.0 + 3.0 * std::tanh ((a - 1.0) / 3.0);
    return x < 0.0 ? -y : y;
}

/** Last-resort output protection: linear up to |x| = 8, ceiling +-16 (never reached by normal material). */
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

/** One-pole low-pass with a corner frequency. */
struct LowPass1
{
    void prepare (double fs, double hz) noexcept
    {
        a = std::exp (-dsp::kTwoPi * hz / fs);
        z = 0.0;
    }
    void reset() noexcept { z = 0.0; }
    double process (double x) noexcept
    {
        z = dsp::flushTiny (a * z + (1.0 - a) * x);
        return z;
    }
    double a = 0.0, z = 0.0;
};

/** Balance pan law with unity gain at the centre (pan -1 .. +1). */
inline void panGains (double pan, double& left, double& right) noexcept
{
    const double a = (std::clamp (pan, -1.0, 1.0) + 1.0) * dsp::kPi * 0.25;
    left = 1.4142135623730951 * std::cos (a);
    right = 1.4142135623730951 * std::sin (a);
}

/** Value text with a unit suffix ("35 %"), for core::makeFloat(). */
inline core::TextFn unitText (int decimals, const char* unit)
{
    const std::string u = unit;
    return [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; };
}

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

/** Item 0 = "Off" (free running / milliseconds), then every note value straight, dotted, triplet. */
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
} // namespace ofx::tremolovibratopan::util
