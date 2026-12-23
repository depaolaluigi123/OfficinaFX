// Text of the parameters and the tempo-sync division list, shared by processor, strings and tests.
#pragma once

#include "FreqShiftIds.h"

#include <ofx/core/ParamHelpers.h>
#include <ofx/dsp/TempoSync.h>

#include <cmath>

namespace ofx::fshift
{
inline const char* divisionBaseName (int d) noexcept
{
    static const char* names[6] = { "1/32", "1/16", "1/8", "1/4", "1/2", "1/1" };
    return names[std::clamp (d, 0, 5)];
}

inline juce::StringArray divisionChoices()
{
    juce::StringArray a;
    for (int d = 0; d < 6; ++d)
    {
        a.add (divisionBaseName (d));
        a.add (juce::String (divisionBaseName (d)) + " dotted");
        a.add (juce::String (divisionBaseName (d)) + " triplet");
    }
    return a;
}

/** Length in quarter-note beats of a `division` choice index. */
inline double divisionBeats (int index) noexcept
{
    index = std::clamp (index, 0, kNumDivisions - 1);
    return dsp::syncedBeats (index / 3 + 1, index % 3); // NoteDivision 1/32 is element 1
}

/** "+1.25 kHz", "-50 Hz" (the sign is always shown except at 0). */
inline juce::String formatSignedFrequency (float hz)
{
    if (std::abs (hz) < 0.005f)
        return "0 Hz";
    return (hz < 0.0f ? "-" : "+") + core::formatFrequency (std::abs (hz));
}

inline float parseSignedFrequency (const juce::String& text)
{
    const auto t = text.trim();
    const float v = core::parseFrequency (t.removeCharacters ("+-"));
    return t.startsWithChar ('-') ? -v : v;
}
} // namespace ofx::fshift
