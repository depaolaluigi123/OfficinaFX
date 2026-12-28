// OfficinaFX Rig Chain - rotary, ring modulator, doubler, auto pan, ensemble, slicer, widener. GPLv3.
#pragma once

#include "DrivePedals2.h"
#include "GrainShifter.h"
#include "StepClock.h"

namespace ofx::rigchain
{
/** Horn above 800 Hz, drum below, each with its own speed and inertia; doppler and level change,
    picked up by two microphones a quarter turn apart. */
class RotaryPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        split.prepare (fs, 2);
        split.setFrequency (0, 800.0);
        horn.prepare ((int) (0.004 * fs) + 8);
        drum.prepare ((int) (0.004 * fs) + 8);
        for (auto* k : { &drive, &balance, &distance, &mix, &doppler })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        split.reset();
        horn.reset();
        drum.reset();
        for (auto* k : { &drive, &balance, &distance, &mix, &doppler })
            k->reset();
        phase[0] = phase[1] = 0.0;
        speed[0] = speed[1] = -1.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Rotary);
        const auto value = [&info, k] (int i) { return (double) knobValue (info.knobs[i], k[i]); };
        const int s = stepIndex (info.knobs[0], k[0]); // brake, slow, fast
        target[0] = s == 1 ? value (1) : s == 2 ? value (2) : 0.0;
        target[1] = target[0] * (s == 2 ? 5.7 / 6.7 : 0.7 / 0.8);
        const double up = value (3), down = value (4);
        for (int rotor = 0; rotor < 2; ++rotor)
        {
            const double slower = rotor == 0 ? 1.0 : 1.3 / 0.3; // the drum is heavier
            rise[rotor] = 1.0 - std::exp (-1.0 / (up * slower * fs));
            fall[rotor] = 1.0 - std::exp (-1.0 / (down * slower * fs));
        }
        doppler.set (value (5) * 0.01);
        drive.set (k[6]);
        balance.set (k[7]);
        distance.set (k[8]);
        mix.set (k[9]);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double g = 1.0 + 8.0 * drive.next() * 1.0;
            double band[dsp::Crossover::kMaxBands];
            split.process (std::tanh (0.5 * ((double) l[i] + r[i]) * g) / std::pow (g, 0.7), band);
            for (int k = 0; k < 2; ++k)
            {
                speed[k] = speed[k] < 0.0 ? target[k] : speed[k] + (target[k] > speed[k] ? rise[k] : fall[k]) * (target[k] - speed[k]);
                phase[k] += speed[k] / fs;
                phase[k] -= std::floor (phase[k]);
            }
            const double bal = balance.next(), near = 1.0 - 0.6 * distance.next();
            const double high = std::min (1.0, 2.0 * bal), low = std::min (1.0, 2.0 * (1.0 - bal));
            // the delay swings around a base that keeps the reading point behind the input
            const double shift = doppler.next();
            const double hornSwing = 0.00045 * near * shift, drumSwing = 0.00012 * near * shift;
            const double hornBase = std::max (0.0008, hornSwing + 0.0002), drumBase = std::max (0.0008, drumSwing + 0.0002);
            horn.write (band[1]);
            drum.write (band[0]);
            double out[2];
            for (int c = 0; c < 2; ++c)
            {
                const double a = juce::MathConstants<double>::twoPi * (phase[0] + 0.25 * c);
                const double b = juce::MathConstants<double>::twoPi * (-phase[1] + 0.25 * c);
                const double h = horn.read ((hornBase + hornSwing * std::sin (a)) * fs) * (1.0 - 0.6 * near * (0.5 - 0.5 * std::cos (a)));
                const double d = drum.read ((drumBase + drumSwing * std::sin (b)) * fs) * (1.0 - 0.45 * near * (0.5 - 0.5 * std::cos (b)));
                out[c] = 1.35 * (high * h + low * d);
            }
            horn.advance();
            drum.advance();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            l[i] = (float) (dry * l[i] + wet * out[0]);
            r[i] = (float) (dry * r[i] + wet * out[1]);
        }
    }

private:
    double fs = 44100.0, phase[2] = {}, speed[2] = { -1.0, -1.0 }, target[2] = {}, rise[2] = {}, fall[2] = {};
    dsp::Crossover split;
    dsp::FractionalDelay horn, drum;
    Knob drive, balance, distance, mix, doppler;
};

class RingModPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        hz.prepare (fs);
        depth.prepare (fs);
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        hz.reset();
        depth.reset();
        mix.reset();
        for (auto& p : tone)
            p.reset();
        carrier = lfo = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (RingMod);
        hz.set (knobValue (info.knobs[0], k[0]));
        for (auto& p : tone)
            p.set (fs, 1000.0 * std::pow (18.0, (double) k[1]));
        rate = knobValue (info.knobs[2], k[2]);
        depth.set (k[3]);
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            lfo = std::fmod (lfo + rate / fs, 1.0);
            const double f = hz.next() * std::pow (2.0, 2.0 * depth.next() * std::sin (juce::MathConstants<double>::twoPi * lfo));
            carrier = std::fmod (carrier + f / fs, 1.0);
            const double s = juce::MathConstants<double>::sqrt2 * std::sin (juce::MathConstants<double>::twoPi * carrier);
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                io[c][i] = (float) (dry * x + wet * tone[c].lp (x * s));
            }
        }
    }

private:
    double fs = 44100.0, carrier = 0.0, lfo = 0.0, rate = 1.0;
    Pole tone[2];
    Knob hz, depth, mix;
};

/** Two delayed voices, the left one detuned up and the right one down. */
class DoublerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& v : voice)
            v.prepare (fs, 0.11, 0.025);
        time.prepare (fs, 80.0);
        for (auto* k : { &feedback, &stereo, &mix })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& v : voice)
            v.reset();
        time.reset();
        for (auto* k : { &feedback, &stereo, &mix })
            k->reset();
        last[0] = last[1] = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Doubler);
        cents = knobValue (info.knobs[0], k[0]);
        time.set (knobValue (info.knobs[1], k[1]) * 0.001 * fs);
        feedback.set (0.8 * k[2]);
        stereo.set (k[3]);
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        const double up = std::pow (2.0, cents / 1200.0);
        for (int i = 0; i < n; ++i)
        {
            const double t = time.next(), fb = feedback.next(), s = 0.5 + 0.5 * stereo.next();
            const double window = std::min (0.025 * fs, 1.6 * t);
            const double in[2] = { l[i], r[i] };
            for (int c = 0; c < 2; ++c)
            {
                voice[c].setWindow (window);
                last[c] = voice[c].process (in[c] + fb * last[c], std::max (0.0, t - 0.5 * window), c == 0 ? up : 1.0 / up);
            }
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            l[i] = (float) (dry * in[0] + wet * (s * last[0] + (1.0 - s) * last[1]));
            r[i] = (float) (dry * in[1] + wet * (s * last[1] + (1.0 - s) * last[0]));
        }
    }

private:
    double fs = 44100.0, cents = 8.0, last[2] = {};
    GrainShifter voice[2];
    Knob time, feedback, stereo, mix;
};

/** Constant power panning; with no width the signal is left untouched. */
class AutoPanPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        width.prepare (fs);
        reset();
    }
    void reset() override
    {
        width.reset();
        phase = position = 0.0;
        lastPpq = -1.0e18;
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        const auto& info = pedalInfo (AutoPan);
        static constexpr double beats[6] = { 0.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25 };
        const int sync = stepIndex (info.knobs[1], k[1]);
        double hz = knobValue (info.knobs[0], k[0]);
        if (sync > 0)
        {
            hz = std::clamp (tempo.bpm, 20.0, 999.0) / 60.0 / beats[sync];
            if (tempo.playing && tempo.hasPpq && tempo.ppq != lastPpq)
            {
                phase = tempo.ppq / beats[sync] - std::floor (tempo.ppq / beats[sync]);
                lastPpq = tempo.ppq;
            }
        }
        increment = hz / fs;
        shape = stepIndex (info.knobs[2], k[2]);
        width.set (k[3]);
        smooth = 1.0 - std::exp (-1.0 / (0.003 * fs));
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double s = std::sin (juce::MathConstants<double>::twoPi * phase);
            const double v = shape == 0 ? s : shape == 1 ? std::asin (s) * 2.0 / juce::MathConstants<double>::pi : s >= 0.0 ? 1.0 : -1.0;
            phase += increment;
            phase -= std::floor (phase);
            position += smooth * (v - position);
            const double w = width.next();
            if (w == 0.0)
                continue;
            const double a = (w * position + 1.0) * juce::MathConstants<double>::pi / 4.0;
            l[i] = (float) (l[i] * juce::MathConstants<double>::sqrt2 * std::cos (a));
            r[i] = (float) (r[i] * juce::MathConstants<double>::sqrt2 * std::sin (a));
        }
    }

private:
    double fs = 44100.0, phase = 0.0, increment = 0.0, position = 0.0, smooth = 0.0, lastPpq = -1.0e18;
    int shape = 0;
    Knob width;
};

/** String ensemble chorus: voices 120 degrees apart, a slow and a fast modulation on each. */
class EnsemblePedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (0.025 * fs) + 8);
        for (auto* k : { &depth, &six, &mix })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        for (auto& p : tone)
            p.reset();
        for (auto* k : { &depth, &six, &mix })
            k->reset();
        slow = fast = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Ensemble);
        speed = knobValue (info.knobs[0], k[0]);
        depth.set (k[1]);
        six.set (stepIndex (info.knobs[2], k[2]) == 1 ? 1.0 : 0.0);
        for (auto& p : tone)
            p.set (fs, 1500.0 * std::pow (12.0, (double) k[3]));
        mix.set (k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            slow = std::fmod (slow + speed / fs, 1.0);
            fast = std::fmod (fast + 6.0 / fs, 1.0);
            const double d = depth.next(), more = six.next();
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                line[c].write (x);
                double sum[2] = {};
                for (int v = 0; v < 6; ++v)
                {
                    const double offset = (v % 3) / 3.0 + (v / 3) / 6.0 + 0.25 * c;
                    const double ms = (v < 3 ? 8.0 : 13.0) + d * (2.5 * std::sin (juce::MathConstants<double>::twoPi * (slow + offset))
                                                                  + 0.18 * std::sin (juce::MathConstants<double>::twoPi * (fast + offset)));
                    sum[v / 3] += line[c].read (ms * 0.001 * fs);
                }
                line[c].advance();
                const double voices = (sum[0] + more * sum[1]) / std::sqrt (3.0 + 3.0 * more);
                io[c][i] = (float) (dry * x + wet * tone[c].lp (voices));
            }
        }
    }

private:
    double fs = 44100.0, speed = 0.8, slow = 0.0, fast = 0.0;
    dsp::FractionalDelay line[2];
    Pole tone[2];
    Knob depth, six, mix;
};

/** A rhythmic gate with eight patterns of sixteen steps. */
class SlicerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        clock.prepare (fs);
        depth.prepare (fs);
        reset();
    }
    void reset() override
    {
        clock.reset();
        depth.reset();
        gate = 1.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        const auto& info = pedalInfo (Slicer);
        pattern = stepIndex (info.knobs[0], k[0]);
        clock.set (tempo, StepClock::kBeats[stepIndex (info.knobs[1], k[1])]);
        depth.set (k[2]);
        length = 0.05 + 0.95 * k[3];
        smooth = 1.0 - std::exp (-1.0 / ((0.0005 + 0.025 * k[4]) * fs));
    }
    void process (float* l, float* r, int n) override
    {
        static constexpr unsigned patterns[8] = { 0xffffu, 0x5555u, 0x7777u, 0x1111u, 0xddddu, 0x9249u, 0xb6dbu, 0xf0f5u };
        for (int i = 0; i < n; ++i)
        {
            const double p = clock.next();
            const double whole = std::floor (p);
            const int step = (int) ((((long long) whole % 16) + 16) % 16);
            const bool open = ((patterns[pattern] >> step) & 1u) != 0 && p - whole < length;
            gate += smooth * ((open ? 1.0 : 0.0) - gate);
            const float g = (float) (1.0 - depth.next() * (1.0 - gate));
            l[i] *= g;
            r[i] *= g;
        }
    }

private:
    double fs = 44100.0, gate = 1.0, length = 0.6, smooth = 0.0;
    int pattern = 0;
    StepClock clock;
    Knob depth;
};

/** Width acts on the side signal; spread adds a decorrelated copy of the middle to the side only,
    so the mono sum never changes. */
class WidenerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (0.015 * fs) + 8);
        width.prepare (fs);
        spread.prepare (fs);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        for (auto& f : hp)
            f.reset();
        width.reset();
        spread.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        width.set (2.0 * k[0]);
        spread.set (k[1]);
        const double cut = knobValue (pedalInfo (Widener).knobs[2], k[2]);
        for (auto& f : hp)
            setBiquad (f, dsp::BiquadType::HighPass, fs, cut, 0.707);
    }
    void process (float* l, float* r, int n) override
    {
        static constexpr double seconds[3] = { 0.0031, 0.0073, 0.0119 };
        for (int i = 0; i < n; ++i)
        {
            const double mid = 0.5 * ((double) l[i] + r[i]), side = 0.5 * ((double) l[i] - r[i]);
            double y = hp[1].process (hp[0].process (mid));
            for (int a = 0; a < 3; ++a)
            {
                const double z = line[a].read (std::floor (seconds[a] * fs));
                const double v = y + 0.5 * z;
                line[a].write (v);
                line[a].advance();
                y = z - 0.5 * v;
            }
            const double w = width.next(), s = spread.next();
            const double wider = w * (side + 0.7 * s * y);
            // at width 50 % and no spread this is the input again
            l[i] = (float) (l[i] + (wider - side));
            r[i] = (float) (r[i] - (wider - side));
        }
    }

private:
    double fs = 44100.0;
    dsp::FractionalDelay line[3];
    dsp::Biquad hp[2];
    Knob width, spread;
};
} // namespace ofx::rigchain
