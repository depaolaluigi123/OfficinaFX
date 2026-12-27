// OfficinaFX Rig Chain - reverse, multi tap and pitch delays, shimmer, reverse reverb, stutter. GPLv3.
#pragma once

#include "DrivePedals2.h"
#include "GrainShifter.h"
#include "StepClock.h"

#include <ofx/dsp/Fdn.h>
#include <ofx/dsp/PitchShifter.h>

#include <random>

namespace ofx::rigchain
{
/** Delay time of a pedal whose first knobs are Time and Sync (at most two seconds). */
inline double tempoSeconds (int type, const float* k, const dsp::HostTempo& tempo) noexcept
{
    static constexpr double beats[8] = { 0.0, 2.0, 1.0, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
    const auto& info = pedalInfo (type);
    const int sync = stepIndex (info.knobs[1], k[1]);
    const double s = sync == 0 ? knobValue (info.knobs[0], k[0]) * 0.001 : beats[sync] * 60.0 / std::clamp (tempo.bpm, 20.0, 999.0);
    return std::min (s, 2.0);
}

/** Two overlapping grains half a length apart, each reading the line backwards. */
class ReverseDelayPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (4.1 * fs) + 8);
        feedback.prepare (fs);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        for (auto& p : tone)
            p.reset();
        feedback.reset();
        mix.reset();
        age[0] = 0.0;
        length[0] = 0.0;
        length[1] = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        next = std::floor (tempoSeconds (ReverseDelay, k, tempo) * fs);
        feedback.set (0.9 * k[2]);
        for (auto& p : tone)
            p.set (fs, 800.0 * std::pow (20.0, (double) k[3]));
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            if (length[0] <= 0.0)
            {
                length[0] = length[1] = next;
                age[0] = 0.0;
                age[1] = std::floor (0.5 * next);
            }
            double window[2], delay[2];
            for (int g = 0; g < 2; ++g)
            {
                const double s = std::sin (juce::MathConstants<double>::pi * age[g] / length[g]);
                window[g] = s * s;
                delay[g] = 2.0 * age[g] + 1.0;
                age[g] += 1.0;
                if (age[g] >= length[g])
                {
                    age[g] = 0.0;
                    length[g] = next;
                }
            }
            const double fb = feedback.next();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                double y = window[0] * line[c].read (delay[0]) + window[1] * line[c].read (delay[1]);
                y = tone[c].lp (y);
                line[c].write (x + fb * y);
                line[c].advance();
                io[c][i] = (float) (dry * x + wet * y);
            }
        }
    }

private:
    double fs = 44100.0, next = 22050.0, age[2] = {}, length[2] = {};
    dsp::FractionalDelay line[2];
    Pole tone[2];
    Knob feedback, mix;
};

/** Up to six taps panned left and right; the last one, at the set time, feeds back. */
class MultiDelayPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        line.prepare ((int) (2.1 * fs) + 8);
        time.prepare (fs, 150.0);
        feedback.prepare (fs);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        line.reset();
        damp.reset();
        time.reset();
        feedback.reset();
        mix.reset();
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
        damp.set (fs, 5000.0);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double t = time.next(), fb = feedback.next();
            double left = 0.0, right = 0.0, last = 0.0;
            for (int tap = 0; tap < taps; ++tap)
            {
                last = line.read (std::max (1.0, position[tap] * t));
                const double v = gain[tap] * last;
                left += (tap & 1) == 0 ? 1.25 * v : 0.65 * v;
                right += (tap & 1) == 0 ? 0.65 * v : 1.25 * v;
            }
            line.write (0.5 * ((double) l[i] + r[i]) + fb * damp.lp (last));
            line.advance();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            l[i] = (float) (dry * l[i] + wet * left);
            r[i] = (float) (dry * r[i] + wet * right);
        }
    }

private:
    double fs = 44100.0, position[6] = {}, gain[6] = {};
    int taps = 4;
    dsp::FractionalDelay line;
    Pole damp;
    Knob time, feedback, mix;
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
        time.set (knobValue (pedalInfo (ReverseVerb).knobs[0], k[0]) * 0.001 * fs);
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
