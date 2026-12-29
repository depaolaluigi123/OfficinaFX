// OfficinaFX Rig Chain - earlier versions of three time pedals, kept as references for bit identity. GPLv3.
#pragma once

#include <DelayPedal.h>
#include <TimePedals.h>

#include <random>

namespace ofx::rigchain::reference
{
inline KnobDef logk (const char* label, float min, float max, float def, const char* unit) { return { label, min, max, Law::Log, def, unit, "" }; }

class OldDelay : public Pedal
{
public:
    static constexpr double kMaxSeconds = 4.0; ///< as in the delay plugin

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (kMaxSeconds * fs) + 8);
        wow.prepare (fs);
        wow.setFrequency (0.8);
        for (auto* k : { &feedback, &dry, &wet })
            k->prepare (fs);
        glide = 1.0 - std::exp (-1.0 / (0.08 * fs));
        for (auto& p : low)
            p.set (fs, 100.0);
        reset();
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        for (int c = 0; c < 2; ++c)
        {
            high[c].reset();
            low[c].reset();
        }
        wow.reset();
        for (auto* k : { &feedback, &dry, &wet })
            k->reset();
        current = -1.0;
    }

    void setKnobs (const float* k, const dsp::HostTempo& t) override
    {
        target = std::max (2.0, DelayPedal::delaySeconds (k, t) * fs);
        if (current < 0.0)
            current = target;
        feedback.set (0.95 * k[2]);
                static constexpr double base[4] = { 7000.0, 2200.0, 3500.0, 7000.0 };
        const double hz = base[mode] * std::pow (2.0, (k[3] - 0.5) * (mode == 0 || mode == 3 ? 2.8 : 2.0));
        for (auto& p : high)
            p.set (fs, hz);
        dry.set (std::min (1.0, 2.0 * (1.0 - k[4])));
        wet.set (std::min (1.0, 2.0 * k[4]));
    }

    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            current += glide * (target - current);
            if (std::abs (target - current) < 1.0e-3)
                current = target;
            double d = current;
            if (mode == 2)
                d += 0.0006 * fs * (1.0 + wow.next());
            const double fb = feedback.next(), dg = dry.next(), wg = wet.next();
            const double in[2] = { l[i], r[i] };
            double echo[2];
            for (int c = 0; c < 2; ++c)
            {
                // the read happens before the write of this sample: a delay of d reads d - 1
                echo[c] = line[c].read (d - 1.0);
                double y = high[c].lp (echo[c]);
                if (mode == 1 || mode == 2)
                    y = std::tanh (y);
                if (mode == 2)
                    y = low[c].hp (y);
                echo[c] = y;
            }
            if (mode == 3) // ping-pong: the mono input enters on the left and bounces
            {
                line[0].write (0.5 * (in[0] + in[1]) + fb * echo[1]);
                line[1].write (fb * echo[0]);
            }
            else
                for (int c = 0; c < 2; ++c)
                    line[c].write (in[c] + fb * echo[c]);
            for (auto& x : line)
                x.advance();
            l[i] = (float) (dg * in[0] + wg * echo[0]);
            r[i] = (float) (dg * in[1] + wg * echo[1]);
        }
    }

private:
    double fs = 44100.0, current = -1.0, target = 2.0, glide = 0.0;
    public:
    int mode = 0; // Digital, Analog, Tape, Ping-pong

private:
    dsp::FractionalDelay line[2];
    Pole high[2], low[2];
    dsp::Lfo wow;
    Knob feedback, dry, wet;
};

class OldMultiDelay : public Pedal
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

class OldReverseVerb : public Pedal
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
        time.set (knobValue (logk ("Time", 100.0f, 1500.0f, 0.6f, "ms"), k[0]) * 0.001 * fs);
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
} // namespace ofx::rigchain::reference
