// OfficinaFX - Audio to MIDI: names of the chord formed by the sounding notes. GPLv3.
#pragma once

#include <juce_core/juce_core.h>

#include <vector>

namespace ofx::a2m
{
/** Index (0 = C) of each name below is the pitch class. `sharpNames` returns "C", "C#"... */
inline const char* pitchClassName (int pc) noexcept
{
    static constexpr const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((pc % 12) + 12) % 12];
}

/** "" for no notes, the note name for one pitch, a chord name (with a slash bass if the lowest note is not the root)
    for major, minor, 5, 7, maj7, m7, sus2, sus4, dim, aug and add9, otherwise the list of the pitches.
    `notes` in ascending order; nameOf translates a pitch class. */
template <class NameOf>
juce::String chordName (const std::vector<int>& notes, NameOf nameOf)
{
    if (notes.empty())
        return {};
    if (notes.size() == 1)
        return nameOf (notes[0] % 12) + juce::String (notes[0] / 12 - 1);

    int mask = 0;
    for (int n : notes)
        mask |= 1 << (n % 12);
    const int bass = notes.front() % 12;

    struct Shape { const char* suffix; int mask; };
    auto m = [] (std::initializer_list<int> intervals)
    {
        int v = 0;
        for (int i : intervals)
            v |= 1 << i;
        return v;
    };
    const Shape shapes[] = { { "", m ({ 0, 4, 7 }) }, { "m", m ({ 0, 3, 7 }) }, { "5", m ({ 0, 7 }) },
                             { "7", m ({ 0, 4, 7, 10 }) }, { "maj7", m ({ 0, 4, 7, 11 }) }, { "m7", m ({ 0, 3, 7, 10 }) },
                             { "sus4", m ({ 0, 5, 7 }) }, { "sus2", m ({ 0, 2, 7 }) }, { "dim", m ({ 0, 3, 6 }) },
                             { "aug", m ({ 0, 4, 8 }) }, { "add9", m ({ 0, 2, 4, 7 }) },
                             { "7", m ({ 0, 4, 10 }) } };
    // the bass as root first, then any other root
    for (int k = 0; k < 12; ++k)
    {
        const int root = (bass + k) % 12;
        if ((mask & (1 << root)) == 0)
            continue;
        const int relative = ((mask >> root) | (mask << (12 - root))) & 0xfff;
        for (const auto& s : shapes)
            if (relative == s.mask)
                return nameOf (root) + juce::String (s.suffix) + (root != bass ? "/" + nameOf (bass) : juce::String());
    }
    juce::StringArray list;
    for (int i = 0; i < 12; ++i)
        if (mask & (1 << ((bass + i) % 12)))
            list.add (nameOf ((bass + i) % 12));
    return list.joinIntoString (" ");
}
} // namespace ofx::a2m
