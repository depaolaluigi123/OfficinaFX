// OfficinaFX Synth - arpeggiator / step sequencer. GPLv3.
#pragma once

#include "Units.h"

#include <ofx/dsp/Lfo.h>

namespace ofx::synth
{
/** Plays the held notes one after the other on a grid of steps measured in quarter note beats.
    The owner asks samplesToNext(), renders that many samples, then advance()s. */
class Arpeggiator
{
public:
    struct Sink
    {
        virtual ~Sink() = default;
        virtual void arpOn (int channel, int note, float velocity) noexcept = 0;
        virtual void arpOff (int channel, int note) noexcept = 0;
    };

    struct Settings
    {
        int mode = arpUp, octaves = 1, length = kArpSteps;
        double stepBeats = 0.25, gate = 0.6, swing = 0.0;
        bool latch = false;
        int state[kArpSteps] = {};
        float velocity[kArpSteps] = {};
    };

    void reset() noexcept
    {
        held = sounding = 0;
        down = 0;
        restart();
        seed = 0x6b8b4567u;
    }

    /** The host position at the start of a block; without it the arpeggiator counts by itself. */
    void setClock (bool hostRunning, double ppq, double beatsPerSample) noexcept
    {
        bps = beatsPerSample;
        if (hostRunning)
        {
            if (! following || std::abs (ppq - beat) > 0.05)
                last = kNoStep; // started or jumped
            beat = ppq;
        }
        following = hostRunning;
    }

    void noteOn (int channel, int note, float velocity) noexcept
    {
        if (latch && down == 0)
            held = 0; // a new chord replaces the latched one
        remove (channel, note);
        if (held < kMaxHeld)
        {
            if (held == 0 && ! following)
            {
                beat = 0.0;
                restart();
            }
            else if (held == 0)
            {
                // wait for the grid unless the step has only just begun
                const double k = std::floor (beat / step);
                last = beat - stepStart ((long long) k) > 0.1 * step ? (long long) k : kNoStep;
                index = 0;
            }
            notes[held++] = { channel, note, velocity, true };
            ++down;
        }
    }

    void noteOff (int channel, int note) noexcept
    {
        for (int i = 0; i < held; ++i)
            if (notes[i].channel == channel && notes[i].note == note && notes[i].down)
            {
                notes[i].down = false;
                down = std::max (0, down - 1);
                if (! latch)
                    erase (i);
                return;
            }
    }

    void set (const Settings& s) noexcept
    {
        settings = s;
        step = std::max (1.0 / 32.0, s.stepBeats);
        if (latch && ! s.latch)
            for (int i = held - 1; i >= 0; --i)
                if (! notes[i].down)
                    erase (i);
        latch = s.latch;
    }

    /** Ends every note it started and forgets what is held. */
    void clear (Sink& sink) noexcept
    {
        release (sink);
        held = down = 0;
        restart();
    }

    bool idle() const noexcept { return held == 0 && sounding == 0; }

    /** Plays what is due now. */
    void process (Sink& sink) noexcept
    {
        constexpr double eps = 1.0e-7;
        if (sounding > 0 && offBeat >= 0.0 && beat + eps >= offBeat)
            release (sink);
        if (held == 0)
        {
            release (sink);
            return;
        }
        long long k = (long long) std::floor (beat / step + eps);
        if (beat + eps < stepStart (k))
            --k; // a swung step that has not begun
        if (k == last || (last != kNoStep && k < last))
            return;
        last = k;

        const int length = std::clamp (settings.length, 1, kArpSteps);
        const int at = (int) (((k % length) + length) % length);
        const int state = settings.state[at];
        const bool tiedNext = settings.state[(at + 1) % length] == stepTie;
        if (state == stepTie && sounding > 0)
        {
            offBeat = tiedNext ? -1.0 : stepStart (k) + settings.gate * stepLength (k);
            return;
        }
        release (sink);
        if (state != stepNote)
            return;
        play (sink, settings.velocity[at]);
        offBeat = tiedNext ? -1.0 : stepStart (k) + settings.gate * stepLength (k);
    }

    /** Samples until something may happen (at least 1). */
    int samplesToNext (int most) const noexcept
    {
        if (idle() || bps <= 0.0)
            return most;
        const long long k = last == kNoStep ? (long long) std::floor (beat / step) : last;
        double next = stepStart (k + 1);
        if (sounding > 0 && offBeat >= 0.0)
            next = std::min (next, offBeat);
        const double samples = std::ceil ((next - beat) / bps - 1.0e-4);
        return (int) std::clamp (samples, 1.0, (double) most);
    }

    void advance (int samples) noexcept { beat += bps * samples; }

private:
    static constexpr int kMaxHeld = 32;
    static constexpr long long kNoStep = -(1LL << 62);
    struct Held
    {
        int channel, note;
        float velocity;
        bool down;
    };

    double stepStart (long long k) const noexcept { return ((double) k + ((k & 1) != 0 ? 0.5 * settings.swing : 0.0)) * step; }
    double stepLength (long long k) const noexcept { return stepStart (k + 1) - stepStart (k); }

    void restart() noexcept
    {
        last = kNoStep;
        index = 0;
        offBeat = -1.0;
    }
    void erase (int i) noexcept
    {
        for (int j = i; j + 1 < held; ++j)
            notes[j] = notes[j + 1];
        --held;
    }
    void remove (int channel, int note) noexcept
    {
        for (int i = 0; i < held; ++i)
            if (notes[i].channel == channel && notes[i].note == note)
            {
                if (notes[i].down)
                    down = std::max (0, down - 1);
                erase (i);
                return;
            }
    }
    void release (Sink& sink) noexcept
    {
        for (int i = 0; i < sounding; ++i)
            sink.arpOff (active[i].channel, active[i].note);
        sounding = 0;
        offBeat = -1.0;
    }
    void start (Sink& sink, int channel, int note, float velocity) noexcept
    {
        if (note > 127 || sounding >= kMaxHeld)
            return;
        active[sounding++] = { channel, note, velocity, true };
        sink.arpOn (channel, note, velocity);
    }
    void play (Sink& sink, float stepVelocity) noexcept
    {
        const int octaves = std::clamp (settings.octaves, 1, 4);
        const auto velocity = [stepVelocity] (float played) { return std::clamp (played * stepVelocity * 1.25f, 0.01f, 1.0f); };
        if (settings.mode == arpChord)
        {
            const int octave = (int) (index % octaves);
            for (int i = 0; i < held; ++i)
                start (sink, notes[i].channel, notes[i].note + 12 * octave, velocity (notes[i].velocity));
            ++index;
            return;
        }
        int order[kMaxHeld];
        for (int i = 0; i < held; ++i)
            order[i] = i;
        if (settings.mode != arpPlayed)
            std::sort (order, order + held, [this] (int a, int b) { return notes[a].note < notes[b].note; });

        const int total = held * octaves;
        int pos = 0;
        switch (settings.mode)
        {
            case arpDown: pos = total - 1 - (int) (index % total); break;
            case arpUpDown:
            {
                const int cycle = total > 1 ? 2 * total - 2 : 1;
                pos = (int) (index % cycle);
                if (pos >= total)
                    pos = cycle - pos;
                break;
            }
            case arpRandom: pos = (int) (xorshift (seed) % (std::uint32_t) total); break;
            default: pos = (int) (index % total); break;
        }
        ++index;
        const auto& n = notes[order[pos % held]];
        start (sink, n.channel, n.note + 12 * (pos / held), velocity (n.velocity));
    }

    Settings settings;
    Held notes[kMaxHeld] = {}, active[kMaxHeld] = {};
    int held = 0, sounding = 0, down = 0;
    long long last = kNoStep, index = 0;
    double beat = 0.0, bps = 0.0, step = 0.25, offBeat = -1.0;
    bool following = false, latch = false;
    std::uint32_t seed = 0x6b8b4567u;
};
} // namespace ofx::synth
