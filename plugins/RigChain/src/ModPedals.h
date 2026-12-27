// OfficinaFX Rig Chain - chorus, flanger, phaser, vibe, vibrato and tremolo. GPLv3.
#pragma once

#include "DrivePedals.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>

namespace ofx::rigchain
{
/** Equal-power dry/wet with about -1 dB at the centre of the knob; mix 0 is exactly dry. */
inline void mixLaw (double mix, double& dry, double& wet) noexcept
{
    const double a = mix * juce::MathConstants<double>::halfPi;
    const double trim = 1.0 - 0.11 * std::sin (2.0 * a);
    dry = std::cos (a) * trim;
    wet = std::sin (a) * trim;
}

class ChorusPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (0.02 * fs) + 8);
        lfo.prepare (fs);
        depth.prepare (fs);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        for (auto& p : tone)
            p.reset();
        lfo.reset();
        depth.reset();
        mix.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        lfo.setFrequency (knobValue (pedalInfo (Chorus).knobs[0], k[0]));
        depth.set (k[1]);
        for (auto& p : tone)
            p.set (fs, 1500.0 * std::pow (10.0, (double) k[2]));
        mix.set (k[3]);
    }
    void process (float* l, float* r, int n) override
    {
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double phase = lfo.getPhase() * juce::MathConstants<double>::twoPi;
            lfo.next();
            const double mod[2] = { std::sin (phase), std::cos (phase) };
            const double d = depth.next();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = ch[c][i];
                const double w = tone[c].lp (line[c].process (x, (0.0075 + 0.0025 * d * mod[c]) * fs));
                ch[c][i] = (float) (dry * x + wet * w);
            }
        }
    }

private:
    double fs = 44100.0;
    dsp::FractionalDelay line[2];
    Pole tone[2];
    dsp::Lfo lfo;
    Knob depth, mix;
};

class FlangerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (0.01 * fs) + 8);
        lfo.prepare (fs);
        for (auto* k : { &depth, &manual, &feedback, &mix })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        lfo.reset();
        for (auto* k : { &depth, &manual, &feedback, &mix })
            k->reset();
        last[0] = last[1] = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        lfo.setFrequency (knobValue (pedalInfo (Flanger).knobs[0], k[0]));
        depth.set (k[1]);
        manual.set (k[2]);
        feedback.set (0.9 * k[3]);
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double m = juce::jlimit (0.0, 1.0, manual.next() + 0.5 * depth.next() * lfo.next());
            const double samples = std::max (1.0, 0.0003 * std::pow (8.0 / 0.3, m) * fs);
            const double fb = feedback.next(), mx = mix.next();
            for (int c = 0; c < 2; ++c)
            {
                const double x = ch[c][i];
                // one extra sample of loop delay is the feedback path itself
                line[c].write (x + fb * last[c]);
                last[c] = line[c].read (samples);
                line[c].advance();
                const double y = (1.0 - mx) * x + mx * last[c];
                ch[c][i] = (float) (y * (1.0 + 0.3 * (1.0 - std::abs (2.0 * mx - 1.0)) * (1.0 - 0.6 * fb)));
            }
        }
    }

private:
    double fs = 44100.0, last[2] = {};
    dsp::FractionalDelay line[2];
    dsp::Lfo lfo;
    Knob depth, manual, feedback, mix;
};

/** First-order all-pass with a given corner frequency. */
struct AllPass1
{
    double z = 0.0;
    static double coefficient (double fs, double hz) noexcept
    {
        const double g = std::tan (juce::MathConstants<double>::pi * std::min (hz, 0.45 * fs) / fs);
        return (g - 1.0) / (g + 1.0);
    }
    double process (double x, double a) noexcept
    {
        const double y = a * x + z;
        z = x - a * y;
        if (std::abs (z) < 1.0e-20)
            z = 0.0;
        return y;
    }
};

class PhaserPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        lfo.prepare (fs);
        for (auto* k : { &depth, &feedback, &mix })
            k->prepare (fs);
        fadeStep = 1.0 / (0.020 * fs);
        reset();
    }
    void reset() override
    {
        for (auto& c : ap)
            for (auto& a : c)
                a.z = 0.0;
        first = true;
        lfo.reset();
        for (auto* k : { &depth, &feedback, &mix })
            k->reset();
        last[0] = last[1] = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        lfo.setFrequency (knobValue (pedalInfo (Phaser).knobs[0], k[0]));
        depth.set (k[1]);
        feedback.set (0.8 * k[2]);
        wanted = 2 + 2 * stepIndex (pedalInfo (Phaser).knobs[3], k[3]);
        if (first)
            stages = target = wanted;
        first = false;
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double a = AllPass1::coefficient (fs, 600.0 * std::pow (2.0, 2.5 * depth.next() * lfo.next()));
            const double fb = feedback.next(), mx = mix.next();
            // a new number of stages is faded in from the other tap of the same chain
            if (target == stages && wanted != stages)
            {
                target = wanted;
                fade = 0.0;
                for (auto& c : ap)
                    for (int s = stages; s < target; ++s)
                        c[s].z = 0.0;
            }
            if (target != stages)
                fade += fadeStep;
            for (int c = 0; c < 2; ++c)
            {
                const double x = ch[c][i];
                double y = x + fb * last[c], from = 0.0, to = 0.0;
                for (int s = 0; s < std::max (stages, target); ++s)
                {
                    y = ap[c][s].process (y, a);
                    if (s == stages - 1)
                        from = y;
                    if (s == target - 1)
                        to = y;
                }
                y = target == stages ? from : from + std::min (1.0, fade) * (to - from);
                last[c] = y;
                ch[c][i] = (float) (((1.0 - mx) * x + mx * y) * (1.0 - 0.3 * fb));
            }
            if (fade >= 1.0)
            {
                stages = target;
                fade = 0.0;
            }
        }
    }

private:
    double fs = 44100.0, last[2] = {};
    double fade = 0.0, fadeStep = 0.001;
    int stages = 4, target = 4, wanted = 4;
    bool first = true;
    AllPass1 ap[2][8];
    dsp::Lfo lfo;
    Knob depth, feedback, mix;
};

/** Four all-pass stages with staggered corners, swept by a lamp-like (asymmetric, lagging) LFO. */
class VibePedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        lfo.prepare (fs);
        rise = 1.0 - std::exp (-1.0 / (0.012 * fs));
        fall = 1.0 - std::exp (-1.0 / (0.035 * fs));
        intensity.prepare (fs);
        level.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& c : ap)
            for (auto& a : c)
                a.z = 0.0;
        lfo.reset();
        intensity.reset();
        level.reset();
        lamp = 0.0;
        counter = 0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        lfo.setFrequency (knobValue (pedalInfo (Vibe).knobs[0], k[0]));
        intensity.set (k[1]);
        vibrato = stepIndex (pedalInfo (Vibe).knobs[2], k[2]) == 1;
        level.set (dbGain ((k[3] - 0.5) * 24.0));
    }
    void process (float* l, float* r, int n) override
    {
        static constexpr double corner[4] = { 90.0, 260.0, 900.0, 3200.0 };
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double drive = std::pow (0.5 + 0.5 * lfo.next(), 1.8);
            lamp += (drive > lamp ? rise : fall) * (drive - lamp);
            const double sweep = intensity.next() * 2.5 * (lamp - 0.35);
            if (counter == 0)
                for (int s = 0; s < 4; ++s)
                    coeff[s] = AllPass1::coefficient (fs, corner[s] * std::pow (2.0, sweep));
            counter = (counter + 1) & 7;
            const double g = level.next();
            for (int c = 0; c < 2; ++c)
            {
                const double x = ch[c][i];
                double y = x;
                for (int s = 0; s < 4; ++s)
                    y = ap[c][s].process (y, coeff[s]);
                ch[c][i] = (float) ((vibrato ? y : 0.62 * (x + y)) * g);
            }
        }
    }

private:
    double fs = 44100.0, lamp = 0.0, rise = 0.0, fall = 0.0, coeff[4] = {};
    int counter = 0;
    bool vibrato = false;
    AllPass1 ap[2][4];
    dsp::Lfo lfo;
    Knob intensity, level;
};

class VibratoPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (0.02 * fs) + 8);
        lfo.prepare (fs);
        depth.prepare (fs, 50.0);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        lfo.reset();
        depth.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        lfo.setFrequency (knobValue (pedalInfo (Vibrato).knobs[0], k[0]));
        depth.set (k[1]);
        lfo.setShape (stepIndex (pedalInfo (Vibrato).knobs[2], k[2]) == 1 ? dsp::LfoShape::Triangle : dsp::LfoShape::Sine);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double samples = (0.005 + 0.003 * depth.next() * lfo.next()) * fs;
            l[i] = (float) line[0].process (l[i], samples);
            r[i] = (float) line[1].process (r[i], samples);
        }
    }

private:
    double fs = 44100.0;
    dsp::FractionalDelay line[2];
    dsp::Lfo lfo;
    Knob depth;
};

class TremoloPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& o : lfo)
            o.prepare (fs);
        smooth = 1.0 - std::exp (-1.0 / (0.002 * fs));
        depth.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& o : lfo)
            o.reset();
        depth.reset();
        state[0] = state[1] = 1.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo& t) override
    {
        static constexpr double beats[6] = { 0.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25 };
        const auto& info = pedalInfo (Tremolo);
        depth.set (k[1]);
        const int shape = stepIndex (info.knobs[2], k[2]);
        const int sync = stepIndex (info.knobs[3], k[3]);
        for (auto& o : lfo)
        {
            o.setShape (shape == 1 ? dsp::LfoShape::Triangle : shape == 2 ? dsp::LfoShape::Square : dsp::LfoShape::Sine);
            if (sync == 0)
                o.setFrequency (knobValue (info.knobs[0], k[0]));
            else
            {
                o.setTempoSync (t.bpm, beats[sync]);
                if (t.playing && t.hasPpq)
                    o.lockToPpq (t.ppq, beats[sync]);
            }
        }
        lfo[1].setPhaseOffset (0.5 * k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double d = depth.next();
            for (int c = 0; c < 2; ++c)
            {
                const double g = 1.0 - d * (0.5 - 0.5 * lfo[c].next());
                state[c] += smooth * (g - state[c]);
                ch[c][i] = (float) (ch[c][i] * state[c] * (1.0 + 0.25 * d));
            }
        }
    }

private:
    double fs = 44100.0, smooth = 0.0, state[2] = { 1.0, 1.0 };
    dsp::Lfo lfo[2];
    Knob depth;
};
} // namespace ofx::rigchain
