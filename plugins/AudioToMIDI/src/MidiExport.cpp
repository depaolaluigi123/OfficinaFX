#include "MidiExport.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace ofx::a2m
{
juce::MidiFile makeMidiFile (const std::vector<TakeEvent>& events, const ExportSettings& s)
{
    const double ticksPerSample = s.bpm / 60.0 / s.sampleRate * kTicksPerQuarter;
    auto tickOf = [&] (std::int64_t t)
    {
        return (double) std::max<std::int64_t> (0, t - s.start) * ticksPerSample + s.offsetQuarters * kTicksPerQuarter;
    };

    struct Note
    {
        double on, off;
        int channel, note, velocity;
    };
    struct Other
    {
        double tick;
        int status, data1, data2;
    };
    std::vector<Note> notes;
    std::vector<Other> others;
    std::map<int, size_t> open;
    for (const auto& e : events)
    {
        const int kind = e.status & 0xf0, key = (e.status & 0x0f) * 128 + e.data1;
        if (kind == 0x90 || kind == 0x80)
        {
            const auto found = open.find (key);
            if (found != open.end())
            {
                notes[found->second].off = tickOf (e.time);
                open.erase (found);
            }
            if (kind == 0x90)
            {
                open[key] = notes.size();
                notes.push_back ({ tickOf (e.time), tickOf (s.end), e.status & 0x0f, e.data1, e.data2 });
            }
        }
        else
            others.push_back ({ tickOf (e.time), e.status, e.data1, e.data2 });
    }

    const double grid = s.gridQuarters * kTicksPerQuarter;
    for (auto& n : notes)
    {
        n.off = std::max (n.off, n.on + 1.0);
        if (grid > 0.0)
        {
            const double shift = s.strength * (std::round (n.on / grid) * grid - n.on);
            n.on += shift;
            n.off += shift;
        }
    }
    // a note ends before the next one of the same key begins
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.on < b.on; });
    std::map<int, size_t> last;
    std::vector<bool> keep (notes.size(), true);
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const int key = notes[i].channel * 128 + notes[i].note;
        const auto found = last.find (key);
        if (found != last.end())
        {
            auto& before = notes[found->second];
            before.off = std::min (before.off, notes[i].on);
            if (std::llround (before.off) <= std::llround (before.on))
                keep[found->second] = false;
        }
        last[key] = i;
    }

    juce::MidiMessageSequence track;
    track.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60.0e6 / s.bpm)));
    track.addEvent (juce::MidiMessage::timeSignatureMetaEvent (s.numerator, s.denominator));
    // order at equal times: offs, then bends and controllers, then ons
    auto add = [&] (double tick, int status, int d1, int d2)
    {
        const std::uint8_t bytes[3] = { (std::uint8_t) status, (std::uint8_t) d1, (std::uint8_t) d2 };
        track.addEvent (juce::MidiMessage (bytes, 3, (double) std::llround (tick)));
    };
    struct Item
    {
        long long tick;
        int order, status, data1, data2;
    };
    std::vector<Item> items;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        if (! keep[i])
            continue;
        const auto& n = notes[i];
        const long long on = std::llround (n.on), off = std::max (on + 1, std::llround (n.off));
        items.push_back ({ on, 2, 0x90 | n.channel, n.note, n.velocity });
        items.push_back ({ off, 0, 0x80 | n.channel, n.note, 0 });
    }
    for (const auto& o : others)
        items.push_back ({ std::llround (o.tick), 1, o.status, o.data1, o.data2 });
    std::stable_sort (items.begin(), items.end(), [] (const Item& a, const Item& b)
                      { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });
    for (const auto& i : items)
        add ((double) i.tick, i.status, i.data1, i.data2);

    juce::MidiFile file;
    file.setTicksPerQuarterNote (kTicksPerQuarter);
    file.addTrack (track);
    return file;
}
} // namespace ofx::a2m
