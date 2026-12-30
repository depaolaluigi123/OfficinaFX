// Officina Slicer - the ready patterns: 16 steps each.
#pragma once

#include "SlicerIds.h"

namespace ofx::slicer
{
/** One character per step: '.' silent, '1'..'9' level in ninths, then '-' after a step = tied to the next. */
inline constexpr const char* kPatternText[kPatterns] = {
    // the eight of the chain's pedal
    "9999999999999999",
    "9.9.9.9.9.9.9.9.",
    "999.999.999.999.",
    "9...9...9...9...",
    "9.999.999.999.99",
    "9..9..9..9..9..9",
    "99.99.99.99.99.9",
    "9.9.9999....9999",
    // more
    "9-99..9.9-99..9.9.",
    "9.5.3.5.9.5.3.5.",
    "..9...9...9...9.",
    "9-999.9.9-999.9.9.",
    "9876543298765432",
    "2345678923456789",
    "9..5.9..9..5.9..",
    "9-9-9-9-....9.9.9.9."
};

inline constexpr const char* kPatternNames[kPatterns] = {
    "Straight sixteenths",
    "Eighths",
    "Three and a rest",
    "Quarters",
    "Gallop",
    "Dotted eighths",
    "Two and a rest",
    "Break",
    "Tied pairs",
    "Soft accents",
    "Offbeats",
    "Long and short",
    "Falling",
    "Rising",
    "Syncopated",
    "Hold and stutter",
};

struct Step
{
    float level = 0.0f;
    bool tie = false;
};

/** Step `index` (0..15) of a ready pattern. */
inline Step patternStep (int pattern, int index) noexcept
{
    int at = -1;
    for (const char* c = kPatternText[juce::jlimit (0, kPatterns - 1, pattern)]; *c != 0; ++c)
    {
        if (*c == '-')
            continue;
        if (++at == index % 16)
            return { *c == '.' ? 0.0f : (float) (*c - '0') / 9.0f, c[1] == '-' };
    }
    return {};
}
} // namespace ofx::slicer
