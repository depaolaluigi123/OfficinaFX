// OfficinaFX - Audio to MIDI: from tracked notes to a well formed MIDI stream. GPLv3.
#pragma once

#include "Take.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <limits>

namespace ofx::a2m
{
/** Holds the messages until their time and keeps the stream valid whatever it is fed: a note off is sent only for a
    note that is on, a note on for a note that is on is preceded by its off, and flush() leaves nothing hanging. */
class NoteOutput
{
public:
    void reset() noexcept
    {
        pending = 0;
        for (auto& c : on)
            c.fill (false);
        bendValue.fill (8192);
        rewind();
    }

    /** The sample clock starts again (prepareToPlay): forget where the last message went, keep what is on. */
    void rewind() noexcept
    {
        rangeSent.fill (0);
        lastSent = std::numeric_limits<std::int64_t>::min() / 2;
    }

    /** Queues a message for output sample `time`; `takeTime` is where it belongs on the input time line. */
    void add (std::int64_t time, std::int64_t takeTime, int status, int data1, int data2) noexcept
    {
        if (pending >= (int) queue.size())
            return; // cannot happen with the rates of the trackers
        int i = pending;
        while (i > 0 && queue[(size_t) (i - 1)].time > time)
        {
            queue[(size_t) i] = queue[(size_t) (i - 1)];
            --i;
        }
        queue[(size_t) i] = { time, takeTime, (std::uint8_t) status, (std::uint8_t) data1, (std::uint8_t) data2 };
        ++pending;
    }

    /** A queued note off of this note must not come after `time`. */
    void hurryOff (int channel, int note, std::int64_t time) noexcept
    {
        for (int i = 0; i < pending; ++i)
        {
            const auto e = queue[(size_t) i];
            if (e.status == (0x80 | channel) && e.data1 == note && e.time > time)
            {
                for (int j = i; j + 1 < pending; ++j)
                    queue[(size_t) j] = queue[(size_t) (j + 1)];
                --pending;
                add (time, e.takeTime, e.status, e.data1, e.data2);
                return;
            }
        }
    }

    /** Sends what is due in [blockStart, blockStart + numSamples). */
    void write (juce::MidiBuffer& midi, std::int64_t blockStart, int numSamples, Take& take, int shift = 0) noexcept
    {
        begin (blockStart, shift);
        int sent = 0;
        while (sent < pending && queue[(size_t) sent].time < blockStart + numSamples)
        {
            const auto& e = queue[(size_t) sent];
            const int at = (int) std::max<std::int64_t> (0, e.time - blockStart);
            send (midi, at, e, take);
            ++sent;
        }
        for (int i = sent; i < pending; ++i)
            queue[(size_t) (i - sent)] = queue[(size_t) i];
        pending -= sent;
    }

    /** Drops the queue and ends every note that is on, now (at sample 0 of this block). */
    void flush (juce::MidiBuffer& midi, std::int64_t blockStart, std::int64_t takeTime, Take& take, int shift = 0) noexcept
    {
        begin (blockStart, shift);
        pending = 0;
        for (int ch = 0; ch < 16; ++ch)
        {
            for (int n = 0; n < 128; ++n)
                if (on[(size_t) ch][(size_t) n])
                    send (midi, 0, { 0, takeTime, (std::uint8_t) (0x80 | ch), (std::uint8_t) n, 0 }, take);
            if (bendValue[(size_t) ch] != 8192)
                send (midi, 0, { 0, takeTime, (std::uint8_t) (0xe0 | ch), 0, 64 }, take);
        }
        rangeSent.fill (0);
    }

    bool anythingOn() const noexcept
    {
        for (const auto& c : on)
            for (bool b : c)
                if (b)
                    return true;
        for (int b : bendValue)
            if (b != 8192)
                return true;
        return pending > 0;
    }

    /** True the first time it is asked about this channel and range since the last flush. */
    bool needsBendRange (int channel, int semitones) noexcept
    {
        if (rangeSent[(size_t) channel] == semitones)
            return false;
        rangeSent[(size_t) channel] = semitones;
        return true;
    }

private:
    struct Event
    {
        std::int64_t time, takeTime;
        std::uint8_t status, data1, data2;
    };

    void begin (std::int64_t blockStart, int shift) noexcept
    {
        start = blockStart;
        early = shift;
    }

    void put (juce::MidiBuffer& midi, int at, std::int64_t takeTime, int status, int d1, int d2, Take& take) noexcept
    {
        const std::uint8_t bytes[3] = { (std::uint8_t) status, (std::uint8_t) d1, (std::uint8_t) d2 };
        // early by `shift` (negative positions are meant), but never before something already sent
        lastSent = std::max (lastSent, start + at - early);
        midi.addEvent (bytes, 3, (int) (lastSent - start));
        take.add ({ takeTime, bytes[0], bytes[1], bytes[2] });
    }

    void send (juce::MidiBuffer& midi, int at, const Event& e, Take& take) noexcept
    {
        const int kind = e.status & 0xf0, ch = e.status & 0x0f;
        if (kind == 0x90)
        {
            if (on[(size_t) ch][e.data1])
                put (midi, at, e.takeTime, 0x80 | ch, e.data1, 0, take);
            on[(size_t) ch][e.data1] = true;
        }
        else if (kind == 0x80)
        {
            if (! on[(size_t) ch][e.data1])
                return;
            on[(size_t) ch][e.data1] = false;
        }
        else if (kind == 0xe0)
            bendValue[(size_t) ch] = e.data1 | (e.data2 << 7);
        put (midi, at, e.takeTime, e.status, e.data1, e.data2, take);
    }

    std::array<Event, 1024> queue {};
    int pending = 0, early = 0;
    std::int64_t start = 0, lastSent = 0;
    std::array<std::array<bool, 128>, 16> on {};
    std::array<int, 16> bendValue {};
    std::array<int, 16> rangeSent {};
};
} // namespace ofx::a2m
