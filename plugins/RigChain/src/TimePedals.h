// OfficinaFX Rig Chain - multi tap, multiband and pitch delays, shimmer, reverse tail, stutter. GPLv3.
#pragma once

#include "DelayPedal.h"
#include "DrivePedals2.h"
#include "ModPedals.h"
#include "GrainShifter.h"
#include "StepClock.h"

#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/Fdn.h>
#include <ofx/dsp/PitchShifter.h>

#include <random>

namespace ofx::rigchain
{
/** A time knob with a Sync choice: the knob, or the host's beat (at most two seconds). */
inline double syncedSeconds (const KnobDef& time, const KnobDef& sync, float t01, float s01, const dsp::HostTempo& tempo) noexcept
{
    static constexpr double beats[8] = { 0.0, 2.0, 1.0, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
    const int chosen = stepIndex (sync, s01);
    const double s = chosen == 0 ? knobValue (time, t01) * 0.001 : beats[chosen] * 60.0 / std::clamp (tempo.bpm, 20.0, 999.0);
    return std::min (s, 2.0);
}

/** Delay time of a pedal whose first knobs are Time and Sync. */
inline double tempoSeconds (int type, const float* k, const dsp::HostTempo& tempo) noexcept
{
    const auto& info = pedalInfo (type);
    return syncedSeconds (info.knobs[0], info.knobs[1], k[0], k[1], tempo);
}

/** Up to six taps panned left and right; the last one, at the set time, feeds back. Each tap has its own
    colouration. Ping-pong: a second line takes the loop on every other trip and plays with the sides swapped. */
class MultiDelayPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& l : line)
            l.prepare ((int) (2.1 * fs) + 8);
        time.prepare (fs, 150.0);
        feedback.prepare (fs);
        mix.prepare (fs);
        for (auto& side : colour)
            for (auto& c : side)
                c.prepare (fs);
        wow.prepare (fs);
        wow.setFrequency (0.8);
        pingStep = 1.0 / (0.030 * fs);
        reset();
    }
    void reset() override
    {
        for (auto& l : line)
            l.reset();
        for (auto& d : damp)
            d.reset();
        for (auto& side : colour)
            for (auto& c : side)
                c.reset();
        wow.reset();
        time.reset();
        feedback.reset();
        mix.reset();
        ping = -1.0;
        character = -1;
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        const auto& info = pedalInfo (MultiDelay);
        time.set (tempoSeconds (MultiDelay, k, tempo) * fs);
        static constexpr int counts[4] = { 2, 3, 4, 6 };
        taps = counts[stepIndex (info.knobs[2], k[2])];
        const int pattern = stepIndex (info.knobs[3], k[3]);
        double energy = 0.0;
        for (int i = 0; i < taps; ++i)
        {
            const double u = (i + 1.0) / taps;
            // dotted: pairs of a long and a short gap (3:1)
            position[i] = u;
            if (pattern == 1 && (i & 1) == 0 && i + 1 < taps)
                position[i] = (i + 1.5) / taps;
            gain[i] = pattern == 2 ? 0.25 + 0.75 * u : 1.0 - 0.5 * (double) i / taps;
            energy += gain[i] * gain[i];
        }
        for (int i = 0; i < taps; ++i)
            gain[i] /= std::sqrt (energy);
        feedback.set (0.85 * k[4]);
        mix.set (k[5]);
        const int wanted = stepIndex (info.knobs[6], k[6]);
        if (wanted != character)
        {
            character = wanted;
            for (auto& side : colour)
                for (auto& c : side)
                {
                    c.reset();
                    c.setTop (fs, EchoColour::baseHz (character));
                }
        }
        pingOn = stepIndex (info.knobs[7], k[7]) == 1;
        if (ping < 0.0)
            ping = pingOn ? 1.0 : 0.0;
        for (auto& d : damp)
            d.set (fs, 5000.0);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            ping = pingOn ? std::min (1.0, ping + pingStep) : std::max (0.0, ping - pingStep);
            const double fb = feedback.next();
            double t = time.next();
            if (character == EchoColour::kTape)
                t += 0.0006 * fs * (1.0 + wow.next());

            // off: the taps lean left and right; ping-pong: fully left and right (the same power)
            const double near = 1.25 + ping * (1.4142135623730951 - 1.25), far = 0.65 * (1.0 - ping);
            double left = 0.0, right = 0.0, last[2] = { 0.0, 0.0 };
            for (int side = 0; side < (ping > 0.0 ? 2 : 1); ++side)
                for (int tap = 0; tap < taps; ++tap)
                {
                    const double d = std::max (1.0, position[tap] * t);
                    double y = line[side].read (d);
                    if (character != EchoColour::kDigital)
                        y = colour[side][tap].process (y, character, d);
                    last[side] = y;
                    const double v = gain[tap] * y * (side == 0 ? 1.0 : ping);
                    const bool leftTap = ((tap + side) & 1) == 0;
                    left += leftTap ? near * v : far * v;
                    right += leftTap ? far * v : near * v;
                }
            const double back = (1.0 - ping) * last[0] + ping * last[1];
            line[0].write (0.5 * ((double) l[i] + r[i]) + fb * damp[0].lp (back));
            line[1].write (fb * ping * damp[1].lp (last[0]));
            for (auto& x : line)
                x.advance();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            l[i] = (float) (dry * l[i] + wet * left);
            r[i] = (float) (dry * r[i] + wet * right);
        }
    }

private:
    double fs = 44100.0, position[6] = {}, gain[6] = {}, ping = -1.0, pingStep = 0.001;
    int taps = 4, character = -1;
    bool pingOn = false;
    dsp::FractionalDelay line[2];
    Pole damp[2];
    EchoColour colour[2][6];
    dsp::Lfo wow;
    Knob time, feedback, mix;
};

/** Three bands (split at 200 Hz and 2 kHz), each with its own delay, feedback and level. Ping-pong: the mono
    band enters on one side and the repeats cross over; the middle band starts on the right. */
class MultibandDelayPedal : public Pedal
{
public:
    static constexpr int kBands = 3;

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& x : crossover)
        {
            x.prepare (fs, 3);
            x.setFrequency (0, 200.0);
            x.setFrequency (1, 2000.0);
        }
        for (auto& b : band)
        {
            for (auto& s : b.side)
            {
                s.line.prepare ((int) (2.1 * fs) + 8);
                s.colour.prepare (fs);
                s.dc.set (fs, 15.0);
            }
            b.time.prepare (fs, 150.0);
            b.feedback.prepare (fs);
            b.level.prepare (fs);
        }
        mix.prepare (fs);
        wow.prepare (fs);
        wow.setFrequency (0.8);
        pingStep = 1.0 / (0.030 * fs);
        reset();
    }
    void reset() override
    {
        for (auto& x : crossover)
            x.reset();
        for (auto& b : band)
        {
            for (auto& s : b.side)
            {
                s.line.reset();
                s.colour.reset();
                s.dc.reset();
            }
            b.time.reset();
            b.feedback.reset();
            b.level.reset();
        }
        mix.reset();
        wow.reset();
        ping = -1.0;
        character = -1;
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        const auto& info = pedalInfo (MultibandDelay);
        const int wanted = stepIndex (info.knobs[13], k[13]);
        const bool changed = wanted != character;
        character = wanted;
        for (int i = 0; i < kBands; ++i)
        {
            auto& b = band[i];
            b.time.set (std::max (2.0, syncedSeconds (info.knobs[3 * i], info.knobs[10 + i], k[3 * i], k[10 + i], tempo) * fs));
            b.feedback.set (0.95 * k[3 * i + 1]);
            const double db = knobValue (info.knobs[3 * i + 2], k[3 * i + 2]);
            b.level.set (db <= -23.9 ? 0.0 : std::pow (10.0, db / 20.0));
            if (changed)
                for (auto& s : b.side)
                {
                    s.colour.reset();
                    s.colour.setTop (fs, EchoColour::baseHz (character));
                }
        }
        mix.set (k[9]);
        pingOn = stepIndex (info.knobs[14], k[14]) == 1;
        if (ping < 0.0)
            ping = pingOn ? 1.0 : 0.0;
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            ping = pingOn ? std::min (1.0, ping + pingStep) : std::max (0.0, ping - pingStep);
            const double wobble = character == EchoColour::kTape ? 0.0006 * fs * (1.0 + wow.next()) : 0.0;
            const double in[2] = { l[i], r[i] };
            double split[2][dsp::Crossover::kMaxBands];
            for (int c = 0; c < 2; ++c)
                crossover[c].process (std::isfinite (in[c]) ? in[c] : 0.0, split[c]);

            double out[2] = { 0.0, 0.0 };
            for (int j = 0; j < kBands; ++j)
            {
                auto& b = band[j];
                const double d = b.time.next(), fb = b.feedback.next(), level = b.level.next();
                double echo[2];
                for (int c = 0; c < 2; ++c)
                {
                    echo[c] = b.side[c].line.read (std::max (1.0, d + wobble - 1.0));
                    if (character != EchoColour::kDigital)
                        echo[c] = b.side[c].colour.process (echo[c], character, d);
                }
                const double mono = 0.5 * (split[0][j] + split[1][j]);
                const int start = j == 1 ? 1 : 0;
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = b.side[c];
                    const double x = (1.0 - ping) * split[c][j] + ping * (c == start ? mono : 0.0);
                    const double back = (1.0 - ping) * echo[c] + ping * echo[1 - c];
                    double loop = s.dc.hp (fb * back);
                    if (std::abs (loop) > 1.0) // soft limit
                        loop = std::copysign (1.0 + std::tanh (std::abs (loop) - 1.0), loop);
                    s.line.write (x + loop);
                    s.line.advance();
                    out[c] += level * echo[c];
                }
            }
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            l[i] = (float) (dry * in[0] + wet * out[0]);
            r[i] = (float) (dry * in[1] + wet * out[1]);
        }
    }

private:
    struct Side
    {
        dsp::FractionalDelay line;
        EchoColour colour;
        Pole dc;
    };
    struct Band
    {
        Side side[2];
        Knob time, feedback, level;
    };
    double fs = 44100.0, ping = -1.0, pingStep = 0.001;
    int character = -1;
    bool pingOn = false;
    dsp::Crossover crossover[2];
    Band band[kBands];
    dsp::Lfo wow;
    Knob mix;
};

/** A delay whose repeats go through a pitch shifter, so each one moves again. */
class GrainDelayPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (2.1 * fs) + 8);
        for (auto& s : shifter)
            s.prepare (fs, dsp::PitchShifter::Mode::Granular);
        time.prepare (fs, 150.0);
        feedback.prepare (fs);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        for (auto& s : shifter)
            s.reset();
        for (auto& p : tone)
            p.reset();
        time.reset();
        feedback.reset();
        mix.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        const auto& info = pedalInfo (GrainDelay);
        time.set (tempoSeconds (GrainDelay, k, tempo) * fs);
        for (auto& s : shifter)
            s.setSemitones (std::round (knobValue (info.knobs[2], k[2])));
        feedback.set (0.85 * k[3]);
        for (auto& p : tone)
            p.set (fs, 800.0 * std::pow (20.0, (double) k[4]));
        mix.set (k[5]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double t = time.next(), fb = feedback.next();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                const double late = shifter[c].getLatencySamples();
                const double y = tone[c].lp (shifter[c].process ((float) line[c].read (std::max (1.0, t - late))));
                line[c].write (x + fb * y);
                line[c].advance();
                io[c][i] = (float) (dry * x + wet * y);
            }
        }
    }

private:
    double fs = 44100.0;
    dsp::FractionalDelay line[2];
    dsp::PitchShifter shifter[2];
    Pole tone[2];
    Knob time, feedback, mix;
};

/** A reverb whose tail goes back to its input a fifth or one or two octaves higher. The return is
    soft limited, so it stays bounded at every setting. */
class ShimmerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        fdn.prepare (fs, 8);
        fdn.setSize (1.2);
        fdn.setCrossovers (250.0, 4000.0);
        fdn.setModulation (6.0, 0.7);
        shifter.prepare (fs, 0.001, 0.06);
        amount.prepare (fs);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        fdn.reset();
        shifter.reset();
        for (auto* p : { &lp, &hp })
            p->reset();
        amount.reset();
        mix.reset();
        back = 0.0;
        lastDecay = lastTone = -1.0f;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        static constexpr double ratios[3] = { 1.4983, 2.0, 4.0 };
        ratio = ratios[stepIndex (pedalInfo (Shimmer).knobs[2], k[2])];
        amount.set (k[1]);
        mix.set (k[4]);
        if (k[0] == lastDecay && k[3] == lastTone)
            return;
        lastDecay = k[0];
        lastTone = k[3];
        const double t = 0.6 * std::pow (20.0, (double) k[0]);
        fdn.setDecay (t, t, t * (0.25 + 0.5 * k[3]));
        lp.set (fs, 1500.0 * std::pow (8.0, (double) k[3]));
        hp.set (fs, 200.0);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            double a = 0.0, b = 0.0;
            const double feed = 0.6 * amount.next() * back;
            fdn.process (l[i] + feed, r[i] + feed, a, b);
            back = std::tanh (lp.lp (hp.hp (shifter.process (0.5 * (a + b), 0.0, ratio))));
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            l[i] = (float) (dry * l[i] + wet * a);
            r[i] = (float) (dry * r[i] + wet * b);
        }
    }

private:
    double fs = 44100.0, ratio = 2.0, back = 0.0;
    float lastDecay = -1.0f, lastTone = -1.0f;
    dsp::Fdn fdn;
    GrainShifter shifter;
    Pole lp, hp;
    Knob amount, mix;
};

/** Sparse taps that grow louder up to the set time and then stop. */
/** The "Reverse" type of the Reverb pedal: a tail that swells and stops. Knobs: Time, Tone, Mix. */
class ReverseVerbPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        line.prepare ((int) (1.6 * fs) + 8);
        time.prepare (fs, 200.0);
        mix.prepare (fs);
        std::minstd_rand random (7);
        double energy = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < kTaps; ++i)
            {
                const double u = (i + (double) random() / (double) random.max()) / kTaps;
                position[c][i] = u;
                gain[c][i] = std::exp (3.5 * (u - 1.0)) * ((random() & 1u) != 0 ? 1.0 : -1.0);
                energy += 0.5 * gain[c][i] * gain[c][i];
            }
        for (auto& side : gain)
            for (auto& g : side)
                g /= std::sqrt (energy);
        reset();
    }
    void reset() override
    {
        line.reset();
        time.reset();
        mix.reset();
        for (auto& p : tone)
            p.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        time.set ((double) (100.0f * std::pow (15.0f, k[0])) * 0.001 * fs); // 100 .. 1500 ms
        for (auto& p : tone)
            p.set (fs, 1000.0 * std::pow (16.0, (double) k[1]));
        mix.set (k[2]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            line.write (0.5 * ((double) l[i] + r[i]));
            const double t = time.next();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                double y = 0.0;
                for (int tap = 0; tap < kTaps; ++tap)
                    y += gain[c][tap] * line.read (position[c][tap] * t);
                io[c][i] = (float) (dry * io[c][i] + wet * tone[c].lp (y));
            }
            line.advance();
        }
    }

private:
    static constexpr int kTaps = 40;
    double fs = 44100.0, position[2][kTaps] = {}, gain[2][kTaps] = {};
    dsp::FractionalDelay line;
    Pole tone[2];
    Knob time, mix;
};

/** The first slice of every period passes and is recorded, then it repeats until the period ends. */
class StutterPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& b : buffer)
            b.assign ((size_t) (3.0 * fs) + 8, 0.0f);
        clock.prepare (fs);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& b : buffer)
            std::fill (b.begin(), b.end(), 0.0f);
        clock.reset();
        mix.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        const auto& info = pedalInfo (Stutter);
        static constexpr double periods[3] = { 4.0, 2.0, 1.0 };
        period = periods[stepIndex (info.knobs[1], k[1])];
        const double beats = StepClock::kBeats[stepIndex (info.knobs[0], k[0])];
        perBeat = fs * 60.0 / std::clamp (tempo.bpm, 20.0, 999.0);
        length = std::max (16.0, std::min (std::floor (beats * perBeat), (double) buffer[0].size() - 1.0));
        clock.set (tempo, period);
        keep = 1.0 - 0.6 * k[2];
        reverse = stepIndex (info.knobs[3], k[3]) == 1;
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        const double fade = 0.003 * fs;
        for (int i = 0; i < n; ++i)
        {
            const double p = clock.next();
            const double in = (p - std::floor (p)) * period * perBeat; // samples into the period
            const double slice = std::floor (in / length);
            const double offset = std::min (in - slice * length, length - 1.0);
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            // the repeats fade in and out at both ends of each slice
            const double window = std::min ({ 1.0, offset / fade, (length - offset) / fade });
            const double level = std::pow (keep, slice);
            for (int c = 0; c < 2; ++c)
            {
                const float x = io[c][i];
                if (slice < 0.5)
                {
                    buffer[c][(size_t) offset] = x;
                    // the same fade, so that the first repeat does not cut the passing sound
                    if (length < period * perBeat - 1.0)
                        io[c][i] = (float) (x * (dry + (1.0 - dry) * window));
                    continue;
                }
                const auto at = reverse ? (size_t) length - 1 - (size_t) offset : (size_t) offset;
                io[c][i] = (float) (dry * x + wet * window * level * buffer[c][at]);
            }
        }
    }

private:
    double fs = 44100.0, period = 2.0, perBeat = 22050.0, length = 11025.0, keep = 1.0;
    bool reverse = false;
    std::vector<float> buffer[2];
    StepClock clock;
    Knob mix;
};
} // namespace ofx::rigchain
