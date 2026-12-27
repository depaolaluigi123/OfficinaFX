// OfficinaFX Rig Chain - wah, octaver and equalizer. GPLv3.
#pragma once

#include "../../Octaver/src/OctaverEngine.h"
#include "Pedal.h"

#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/SvfFilter.h>

namespace ofx::rigchain
{
class WahPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& f : filter)
            f.prepare (fs);
        lfo.prepare (fs);
        position.prepare (fs);
        for (auto& f : mid)
            f.prepare (fs);
        fade = 1.0 / (0.020 * fs);
        bodyCoeff = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 400.0 / fs);
        topCoeff = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 3000.0 / fs);
        up = 1.0 - std::exp (-1.0 / (0.005 * fs));
        down = 1.0 - std::exp (-1.0 / (0.120 * fs));
        reset();
    }
    void reset() override
    {
        for (auto& f : filter)
            f.reset();
        lfo.reset();
        position.reset();
        resetVintage();
        env = 0.0;
        counter = 0;
        first = true;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        mode = stepIndex (pedalInfo (Wah).knobs[0], k[0]);
        position.set (k[1]);
        sens = k[2];
        lfo.setFrequency (0.1 * std::pow (60.0, (double) k[2]));
        q = 2.0 + 8.0 * k[3];
        wanted = stepIndex (pedalInfo (Wah).knobs[4], k[4]) == 1 ? 1.0 : 0.0;
        if (first)
            voice = wanted;
        first = false;
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double in = std::max (std::abs ((double) l[i]), std::abs ((double) r[i]));
            env += (in > env ? up : down) * (in - env);
            const double l01 = lfo.next();
            const double base = position.next();
            if (counter == 0)
            {
                double p = base;
                if (mode == 1) // auto: the level opens the filter
                    p = base - 0.5 + juce::jlimit (0.0, 1.0, env * (2.0 + 18.0 * sens));
                else if (mode == 2)
                    p = base + 0.5 * l01;
                p = juce::jlimit (0.0, 1.0, p);
                const double hz = 350.0 * std::pow (2200.0 / 350.0, p);
                for (auto& f : filter)
                    f.set (dsp::SvfFilter::Mode::BandPass, hz, q);
                // vintage: 450 .. 1500 Hz, lingering where the vowels are, with a broader peak
                const double u = p + 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * p) / (2.0 * juce::MathConstants<double>::pi);
                for (auto& f : mid)
                    f.set (dsp::SvfFilter::Mode::BandPass, 450.0 * std::pow (1500.0 / 450.0, u), std::max (1.5, 0.6 * q));
            }
            counter = (counter + 1) & 15;
            if (voice <= 0.0 && wanted <= 0.0)
                resetVintage();
            const double g = 1.2 + 0.25 * q; // peak boost grows with the resonance
            if (voice != wanted)
                voice = wanted > voice ? std::min (wanted, voice + fade) : std::max (wanted, voice - fade);
            float* const side[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                const double dry = side[c][i];
                double out = filter[c].process (side[c][i]) * g + 0.15 * dry;
                if (voice > 0.0)
                    out += voice * (vintage (c, dry) - out);
                side[c][i] = (float) out;
            }
        }
    }

private:
    /** Mid focused: a broad peak, a little body below it, nothing sharp above. */
    double vintage (int c, double dry) noexcept
    {
        const double q2 = std::max (1.5, 0.6 * q);
        const double wet = mid[c].process ((float) dry) * vintageGain * (1.2 + 0.25 * q2);
        top1[c] += topCoeff * (wet - top1[c]);
        top2[c] += topCoeff * (top1[c] - top2[c]);
        body[c] += bodyCoeff * (dry - body[c]);
        return top2[c] + 0.316 * body[c];
    }
    void resetVintage() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            mid[c].reset();
            top1[c] = top2[c] = body[c] = 0.0;
        }
    }

    static constexpr double vintageGain = 1.35;
    dsp::SvfFilter mid[2];
    double top1[2] {}, top2[2] {}, body[2] {};
    double voice = 0.0, wanted = 0.0, fade = 0.001, bodyCoeff = 0.0, topCoeff = 0.0;
    bool first = true;
    double fs = 44100.0, env = 0.0, up = 0.0, down = 0.0, q = 6.0, sens = 0.5;
    int mode = 0, counter = 0;
    dsp::SvfFilter filter[2];
    dsp::Lfo lfo;
    Knob position;
};

/** The engine of Officina Octaver: octaves below from the divider (Mono) or the band bank (Poly), octaves above
    from the bank, which works on the whole sound. Knobs: -1, -2, direct, +1, +2 (each 0..2 times) and Mode. */
class OctaverPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        engine.prepare (sampleRate);
        reset();
    }
    void reset() override { engine.reset(); }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Octaver);
        params.engine = stepIndex (info.knobs[5], k[5]) == 1 ? octaver::kPolyEngine : octaver::kMonoEngine;
        params.gain[octaver::kSub1] = 2.0 * k[0];
        params.gain[octaver::kSub2] = 2.0 * k[1];
        params.gain[octaver::kDry] = 2.0 * k[2];
        params.gain[octaver::kUp1] = 2.0 * k[3];
        // a Mode that was never set (0.5) marks a state from before these two knobs: there was no second octave up
        params.gain[octaver::kUp2] = k[5] == 0.5f ? 0.0 : 2.0 * k[4];
    }
    void process (float* l, float* r, int n) override
    {
        const juce::ScopedNoDenormals noDenormals;
        engine.process (params, l, r, n);
    }

private:
    octaver::Engine engine;
    octaver::Params params;
};

/** Low shelf 100 Hz, sweepable mid bell, high shelf 4 kHz; all at 0 dB is flat. */
class EqualizerPedal : public Pedal
{
public:
    void prepare (double fs, int) override
    {
        for (auto& c : band)
            for (auto& f : c)
                f.prepare (fs);
        for (auto* k : { &low, &mid, &freq, &high, &level })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& c : band)
            for (auto& f : c)
                f.reset();
        for (auto* k : { &low, &mid, &freq, &high, &level })
            k->reset();
        counter = 0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Equalizer);
        low.set (knobValue (info.knobs[0], k[0]));
        mid.set (knobValue (info.knobs[1], k[1]));
        freq.set (knobValue (info.knobs[2], k[2]));
        high.set (knobValue (info.knobs[3], k[3]));
        level.set (dbGain (knobValue (info.knobs[4], k[4])));
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double a = low.next(), b = mid.next(), f = freq.next(), c = high.next(), g = level.next();
            if (counter == 0)
                for (auto& ch : band)
                {
                    ch[0].set (dsp::SvfFilter::Mode::LowShelf, 100.0, 0.7, a);
                    ch[1].set (dsp::SvfFilter::Mode::Bell, f, 0.9, b);
                    ch[2].set (dsp::SvfFilter::Mode::HighShelf, 4000.0, 0.7, c);
                }
            counter = (counter + 1) & 15;
            double x = l[i], y = r[i];
            for (int s = 0; s < 3; ++s)
            {
                x = band[0][s].process (x);
                y = band[1][s].process (y);
            }
            l[i] = (float) (x * g);
            r[i] = (float) (y * g);
        }
    }

private:
    dsp::SvfFilter band[2][3];
    Knob low, mid, freq, high, level;
    int counter = 0;
};
} // namespace ofx::rigchain
