// OfficinaFX Rig Chain - envelope, vowel and step filters, graphic and parametric EQ, acoustic simulation. GPLv3.
#pragma once

#include "DrivePedals2.h"
#include "GrainShifter.h"
#include "StepClock.h"

namespace ofx::rigchain
{
/** State variable filter per channel, its coefficients refreshed every 8 samples. */
class EnvFilterPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& f : filter)
            f.prepare (fs);
        env.set (fs, 0.008, 0.150);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& f : filter)
            f.reset();
        env.reset();
        mix.reset();
        counter = 0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (EnvFilter);
        static constexpr dsp::SvfFilter::Mode modes[3] = { dsp::SvfFilter::Mode::LowPass, dsp::SvfFilter::Mode::BandPass,
                                                           dsp::SvfFilter::Mode::HighPass };
        mode = modes[stepIndex (info.knobs[0], k[0])];
        down = stepIndex (info.knobs[1], k[1]) == 1;
        bottomDb = -15.0 - 40.0 * k[2];
        base = knobValue (info.knobs[3], k[3]);
        q = 0.7 + 9.0 * k[4] * k[4];
        mix.set (k[5]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double e = env.next (linkedPeak (l[i], r[i]));
            if (counter == 0)
            {
                const double x = juce::jlimit (0.0, 1.0, (levelDb (e) - bottomDb) / 30.0);
                const double hz = std::min (base * std::pow (2.0, 4.0 * (down ? 1.0 - x : x)), 0.4 * fs);
                for (auto& f : filter)
                    f.set (mode, hz, q);
                makeUp = (mode == dsp::SvfFilter::Mode::BandPass ? 2.2 : 1.4) / std::pow (q, 0.3);
            }
            counter = (counter + 1) & 7;
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                io[c][i] = (float) (dry * x + wet * makeUp * filter[c].process (x));
            }
        }
    }

private:
    double fs = 44100.0, bottomDb = -35.0, base = 400.0, q = 3.0, makeUp = 1.0;
    int counter = 0;
    bool down = false;
    dsp::SvfFilter::Mode mode = dsp::SvfFilter::Mode::LowPass;
    dsp::SvfFilter filter[2];
    Follower env;
    Knob mix;
};

/** Three parallel band-passes at the formants of o, a and e. */
class FormantPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        env.set (fs, 0.010, 0.200);
        vowel.prepare (fs, 40.0);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& v : voice)
            for (auto& f : v)
                f.reset();
        env.reset();
        vowel.reset();
        mix.reset();
        counter = 0;
        phase = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        knob = k[0];
        mode = stepIndex (pedalInfo (Formant).knobs[1], k[1]);
        sens = k[2];
        mix.set (k[3]);
    }
    void process (float* l, float* r, int n) override
    {
        static constexpr double formants[3][3] = { { 500.0, 900.0, 2400.0 }, { 750.0, 1150.0, 2600.0 }, { 450.0, 1900.0, 2600.0 } };
        static constexpr double weights[3] = { 1.0, 0.7, 0.35 };
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double e = env.next (linkedPeak (l[i], r[i]));
            phase = std::fmod (phase + 0.1 * std::pow (40.0, sens) / fs, 1.0);
            double target = knob;
            if (mode == 1)
                target = knob + (1.0 - knob) * juce::jlimit (0.0, 1.0, (levelDb (e) + 20.0 + 40.0 * sens) / 30.0);
            else if (mode == 2)
                target = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * phase);
            vowel.set (target);
            const double p = 2.0 * vowel.next();
            if (counter == 0)
            {
                const int a = p < 1.0 ? 0 : 1;
                const double t = p - a;
                for (int f = 0; f < 3; ++f)
                {
                    const double hz = formants[a][f] * std::pow (formants[a + 1][f] / formants[a][f], t);
                    const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::BandPass, fs, hz, 6.0);
                    voice[0][f].setCoeffs (c);
                    voice[1][f].setCoeffs (c);
                }
            }
            counter = (counter + 1) & 15;
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                double y = 0.0;
                for (int f = 0; f < 3; ++f)
                    y += weights[f] * voice[c][f].process (x);
                io[c][i] = (float) (dry * x + wet * 6.0 * y);
            }
        }
    }

private:
    double fs = 44100.0, knob = 0.0, sens = 0.5, phase = 0.0;
    int mode = 0, counter = 0;
    dsp::Biquad voice[2][3];
    Follower env;
    Knob vowel, mix;
};

/** An eight step sequence of cutoff frequencies. */
class StepFilterPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        clock.prepare (fs);
        for (auto& f : filter)
            f.prepare (fs);
        octave.prepare (fs, 8.0);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        clock.reset();
        for (auto& f : filter)
            f.reset();
        octave.reset();
        mix.reset();
        counter = 0;
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        const auto& info = pedalInfo (StepFilter);
        pattern = stepIndex (info.knobs[0], k[0]);
        clock.set (tempo, StepClock::kBeats[stepIndex (info.knobs[1], k[1])]);
        base = knobValue (info.knobs[2], k[2]);
        range = k[3];
        q = 0.7 + 9.0 * k[4] * k[4];
        mix.set (k[5]);
    }
    void process (float* l, float* r, int n) override
    {
        static constexpr int table[5][8] = { { 0, 1, 2, 3, 4, 5, 6, 7 }, { 7, 6, 5, 4, 3, 2, 1, 0 }, { 0, 2, 4, 6, 7, 5, 3, 1 },
                                             { 3, 7, 1, 5, 0, 6, 2, 4 }, { 7, 0, 7, 0, 7, 0, 7, 0 } };
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const auto step = (long long) std::floor (clock.next());
            octave.set (4.0 * range * table[pattern][(int) (((step % 8) + 8) % 8)] / 7.0);
            const double o = octave.next();
            if (counter == 0)
                for (auto& f : filter)
                    f.set (dsp::SvfFilter::Mode::LowPass, std::min (base * std::pow (2.0, o), 0.4 * fs), q);
            counter = (counter + 1) & 7;
            const double makeUp = 1.2 / std::pow (q, 0.3);
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                io[c][i] = (float) (dry * x + wet * makeUp * filter[c].process (x));
            }
        }
    }

private:
    double fs = 44100.0, base = 400.0, range = 0.7, q = 3.0;
    int pattern = 0, counter = 0;
    StepClock clock;
    dsp::SvfFilter filter[2];
    Knob octave, mix;
};

/** Peaking bands; while every gain is zero the signal is left untouched. */
template <int Bands>
class PeakBands
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        for (auto& g : gain)
            g.prepare (fs);
        level.prepare (fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto& g : gain)
            g.reset();
        level.reset();
        for (auto& c : filter)
            for (auto& f : c)
                f.reset();
        counter = 0;
    }
    void process (float* l, float* r, int n) noexcept
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            bool flat = true;
            double db[Bands];
            for (int b = 0; b < Bands; ++b)
            {
                db[b] = gain[b].next();
                flat = flat && db[b] == 0.0;
            }
            const double out = level.next();
            flat = flat && out == 0.0;
            if (counter == 0)
                for (int b = 0; b < Bands; ++b)
                {
                    const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, std::min (hz[b], 0.45 * fs), q, db[b]);
                    filter[0][b].setCoeffs (c);
                    filter[1][b].setCoeffs (c);
                }
            counter = (counter + 1) & 15;
            const double v = out == 0.0 ? 1.0 : dbGain (out);
            for (int c = 0; c < 2; ++c)
            {
                double y = io[c][i];
                for (auto& f : filter[c])
                    y = f.process (y);
                if (! flat)
                    io[c][i] = (float) (y * v);
            }
        }
    }

    Knob gain[Bands], level;
    double hz[Bands] = {}, q = 1.4;

private:
    double fs = 44100.0;
    int counter = 0;
    dsp::Biquad filter[2][Bands];
};

class GraphicEqPedal : public Pedal
{
public:
    void prepare (double fs, int) override
    {
        for (int b = 0; b < 6; ++b)
            eq.hz[b] = 100.0 * (1 << b);
        eq.prepare (fs);
    }
    void reset() override { eq.reset(); }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        for (int b = 0; b < 6; ++b)
            eq.gain[b].set (knobValue (pedalInfo (GraphicEq).knobs[b], k[b]));
        eq.level.set (0.0);
    }
    void process (float* l, float* r, int n) override { eq.process (l, r, n); }

private:
    PeakBands<6> eq;
};

class ParametricEqPedal : public Pedal
{
public:
    void prepare (double fs, int) override { eq.prepare (fs); }
    void reset() override { eq.reset(); }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (ParametricEq);
        for (int b = 0; b < 2; ++b)
        {
            eq.hz[b] = knobValue (info.knobs[2 * b], k[2 * b]);
            eq.gain[b].set (knobValue (info.knobs[2 * b + 1], k[2 * b + 1]));
        }
        eq.q = 4.0 * std::pow (0.1, (double) k[4]);
        eq.level.set (knobValue (info.knobs[5], k[5]));
    }
    void process (float* l, float* r, int n) override { eq.process (l, r, n); }

private:
    PeakBands<2> eq;
};

/** An EQ, three body resonances and, for twelve strings, a doubled octave. */
class AcousticSimPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& s : shifter)
            s.prepare (fs, 0.02, 0.03);
        for (auto* k : { &body, &level, &twelve })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& v : voice)
        {
            v.hp.reset();
            v.scoop.reset();
            v.top.reset();
            for (auto& f : v.modes)
                f.reset();
        }
        for (auto& s : shifter)
            s.reset();
        for (auto* k : { &body, &level, &twelve })
            k->reset();
        type = -1;
        lastTop = -1.0f;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const int t = stepIndex (pedalInfo (AcousticSim).knobs[0], k[0]);
        body.set (2.0 * k[1]);
        level.set (4.0 * k[3] * k[3]);
        twelve.set (t == 2 ? 0.35 : 0.0);
        if (t == type && k[2] == lastTop)
            return;
        type = t;
        lastTop = k[2];
        static constexpr double modes[3][3] = { { 98.0, 196.0, 390.0 }, { 135.0, 270.0, 520.0 }, { 110.0, 220.0, 440.0 } };
        for (auto& v : voice)
        {
            setBiquad (v.hp, dsp::BiquadType::HighPass, fs, 75.0, 0.7);
            setBiquad (v.scoop, dsp::BiquadType::Peak, fs, 800.0, 0.8, -7.0);
            setBiquad (v.top, dsp::BiquadType::HighShelf, fs, 3500.0, 0.7, -4.0 + 16.0 * k[2]);
            for (int m = 0; m < 3; ++m)
                setBiquad (v.modes[m], dsp::BiquadType::BandPass, fs, modes[t][m], 12.0);
        }
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double b = body.next(), v = level.next(), shimmer = twelve.next();
            for (int c = 0; c < 2; ++c)
            {
                auto& s = voice[c];
                double x = io[c][i];
                x += shimmer * shifter[c].process (x, 0.004 * fs, 2.0);
                double res = 0.0;
                for (auto& f : s.modes)
                    res += f.process (x);
                const double y = s.top.process (s.scoop.process (s.hp.process (x)));
                io[c][i] = (float) (v * (y + b * res));
            }
        }
    }

private:
    struct Voice
    {
        dsp::Biquad hp, scoop, top, modes[3];
    } voice[2];
    double fs = 44100.0;
    int type = -1;
    float lastTop = -1.0f;
    GrainShifter shifter[2];
    Knob body, level, twelve;
};
} // namespace ofx::rigchain
