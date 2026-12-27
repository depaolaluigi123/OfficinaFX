// OfficinaFX Rig Chain - pitch shifter, harmonizer, resonator. GPLv3.
#pragma once

#include "../../Octaver/src/NoteFollower.h"
#include "DrivePedals2.h"

#include <ofx/dsp/PitchShifter.h>

namespace ofx::rigchain
{
/** Keeps a shifted voice silent until its delay line has filled after a reset, then fades it in. */
struct WakeRamp
{
    double age = 0.0, fs = 44100.0;
    void reset (double sampleRate) noexcept
    {
        fs = sampleRate;
        age = -0.07 * fs;
    }
    double next() noexcept
    {
        age += 1.0;
        return juce::jlimit (0.0, 1.0, age / (0.03 * fs));
    }
};

/** The dry signal is never delayed; the shifted voice lags by about 23 ms. */
class PitchShiftPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& s : shifter)
            s.prepare (fs, dsp::PitchShifter::Mode::Granular);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& s : shifter)
            s.reset();
        for (auto& p : tone)
            p.reset();
        mix.reset();
        ramp.reset (fs);
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (PitchShift);
        const double st = std::round (knobValue (info.knobs[0], k[0])) + 0.01 * knobValue (info.knobs[1], k[1]);
        for (auto& s : shifter)
            s.setSemitones (st);
        mix.set (k[2]);
        for (auto& p : tone)
            p.set (fs, 1000.0 * std::pow (18.0, (double) k[3]));
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            const double fade = ramp.next();
            for (int c = 0; c < 2; ++c)
            {
                const float x = io[c][i];
                const double y = fade * tone[c].lp (shifter[c].process (x));
                io[c][i] = (float) (dry * x + wet * y);
            }
        }
    }

private:
    double fs = 44100.0;
    dsp::PitchShifter shifter[2];
    Pole tone[2];
    Knob mix;
    WakeRamp ramp;
};

/** A second voice at a scale interval of the note that is played. */
class HarmonizerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        follower.prepare (fs);
        for (auto& s : shifter)
            s.prepare (fs, dsp::PitchShifter::Mode::Granular);
        shift.prepare (fs, 10.0);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        follower.reset();
        for (auto& s : shifter)
            s.reset();
        for (auto& p : tone)
            p.reset();
        shift.reset();
        mix.reset();
        hz = 0.0;
        counter = 0;
        ramp.reset (fs);
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Harmonizer);
        key = stepIndex (info.knobs[0], k[0]);
        scale = stepIndex (info.knobs[1], k[1]);
        interval = stepIndex (info.knobs[2], k[2]);
        mix.set (k[3]);
        for (auto& p : tone)
            p.set (fs, 1000.0 * std::pow (18.0, (double) k[4]));
    }
    /** Semitones from the MIDI note to its harmony. */
    static int harmony (int note, int key, int scale, int interval) noexcept
    {
        static constexpr int nominal[10] = { -12, -9, -7, -5, -4, 4, 5, 7, 9, 12 };
        static constexpr int degrees[10] = { -7, -5, -4, -3, -2, 2, 3, 4, 5, 7 };
        static constexpr int scales[4][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 },
                                              { 0, 2, 4, 7, 9, -1, -1 }, { 0, 2, 3, 5, 7, 8, 11 } };
        const int size = scale == 2 ? 5 : 7;
        const int rel = ((note - key) % 12 + 12) % 12;
        // nearest note of the scale, the lower one on a tie
        const auto nearest = [&] (int pc)
        {
            int best = 0, distance = 99;
            for (int i = -1; i <= size; ++i)
            {
                const int j = (i + size) % size, v = scales[scale][j] + (i < 0 ? -12 : i == size ? 12 : 0);
                if (std::abs (v - pc) < distance)
                {
                    distance = std::abs (v - pc);
                    best = i;
                }
            }
            return best;
        };
        const auto semis = [&] (int degree)
        {
            const int octave = (int) std::floor ((double) degree / size);
            return 12 * octave + scales[scale][degree - octave * size];
        };
        const int from = nearest (rel);
        if (size == 7)
            return semis (from + degrees[interval]) - semis (from);
        // pentatonic has no diatonic thirds or sixths: the nominal interval, moved onto the scale
        const int to = semis (from) + nominal[interval], pc = ((to % 12) + 12) % 12;
        const int j = nearest (pc);
        return to - pc + semis (j) - semis (from);
    }
    void process (float* l, float* r, int n) override
    {
        static constexpr int nominal[10] = { -12, -9, -7, -5, -4, 4, 5, 7, 9, 12 };
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            if (follower.push (0.5 * ((double) l[i] + r[i])))
                hz = follower.hz(); // kept while the note dies away
            shift.set (hz > 0.0 ? harmony (juce::roundToInt (69.0 + 12.0 * std::log2 (hz / 440.0)), key, scale, interval)
                                : nominal[interval]);
            const double st = shift.next();
            if (counter == 0)
                for (auto& s : shifter)
                    s.setSemitones (st);
            counter = (counter + 1) & 31;
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            const double fade = ramp.next();
            for (int c = 0; c < 2; ++c)
            {
                const float x = io[c][i];
                const double y = fade * tone[c].lp (shifter[c].process (x));
                io[c][i] = (float) (dry * x + wet * y);
            }
        }
    }

private:
    double fs = 44100.0, hz = 0.0;
    int key = 0, scale = 0, interval = 5, counter = 0;
    follow::NoteFollower follower;
    dsp::PitchShifter shifter[2];
    Pole tone[2];
    Knob shift, mix;
    WakeRamp ramp;
};

/** Up to four damped feedback combs tuned to a chord above C3. The feedback is always below one. */
class ResonatorPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& c : line)
            for (auto& d : c)
                d.prepare ((int) (fs / 60.0) + 8);
        for (auto& d : delay)
            d.prepare (fs, 30.0);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& c : line)
            for (auto& d : c)
                d.reset();
        for (auto& c : damp)
            for (auto& p : c)
                p.reset();
        for (auto& d : delay)
            d.reset();
        mix.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Resonator);
        static constexpr int chords[6][4] = { { 0, -1, -1, -1 }, { 0, 7, -1, -1 }, { 0, 4, 7, -1 },
                                              { 0, 3, 7, -1 }, { 0, 5, 7, -1 }, { 0, 4, 7, 10 } };
        const int root = stepIndex (info.knobs[0], k[0]);
        const auto& chord = chords[stepIndex (info.knobs[1], k[1])];
        const double t60 = 0.1 * std::pow (50.0, (double) k[2]);
        const double cutoff = 800.0 * std::pow (12.0, (double) k[3]);
        const double a = std::exp (-juce::MathConstants<double>::twoPi * cutoff / fs);
        voices = 0;
        for (int v = 0; v < 4 && chord[v] >= 0; ++v, ++voices)
        {
            const double hz = 130.8128 * std::pow (2.0, (root + chord[v]) / 12.0);
            delay[v].set (fs / hz - a / (1.0 - a)); // the damping low-pass adds some delay of its own
            feedback[v] = std::min (0.998, std::pow (10.0, -3.0 / (hz * t60)));
        }
        coefficient = a;
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            double d[4];
            for (int v = 0; v < voices; ++v)
                d[v] = delay[v].next();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                double sum = 0.0;
                for (int v = 0; v < voices; ++v)
                {
                    auto& z = damp[c][v].z;
                    z = line[c][v].read (d[v]) * (1.0 - coefficient) + coefficient * z;
                    const double g = feedback[v];
                    const double y = std::sqrt (1.0 - g * g) * x + g * z;
                    line[c][v].write (y);
                    line[c][v].advance();
                    sum += y;
                }
                io[c][i] = (float) (dry * x + wet * std::tanh (sum / std::sqrt ((double) voices)));
            }
        }
    }

private:
    struct State
    {
        double z = 0.0;
        void reset() noexcept { z = 0.0; }
    } damp[2][4];
    double fs = 44100.0, feedback[4] = {}, coefficient = 0.5;
    int voices = 1;
    dsp::FractionalDelay line[2][4];
    Knob delay[4], mix;
};
} // namespace ofx::rigchain
