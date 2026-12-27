// OfficinaFX Rig Chain - delay pedal. GPLv3.
#pragma once

#include "DrivePedals.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>

namespace ofx::rigchain
{
class DelayPedal : public Pedal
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

    /** Delay in seconds asked by the knobs: the beat (the Time knob, or the host's quarter note) times
        the subdivision, never more than kMaxSeconds. */
    static double delaySeconds (const float* k, const dsp::HostTempo& t) noexcept
    {
        const auto& info = pedalInfo (Delay);
        const double beat = stepIndex (info.knobs[1], k[1]) == 1 ? 60.0 / std::max (1.0, t.bpm)
                                                                : 0.001 * knobValue (info.knobs[0], k[0]);
        const int division = stepIndex (info.knobs[6], k[6]);
        return std::min (kMaxSeconds, beat * dsp::syncedBeats (division / 3, division % 3));
    }

    void setKnobs (const float* k, const dsp::HostTempo& t) override
    {
        target = std::max (2.0, delaySeconds (k, t) * fs);
        if (current < 0.0)
            current = target;
        feedback.set (0.95 * k[2]);
        mode = stepIndex (pedalInfo (Delay).knobs[5], k[5]);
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
    int mode = 0;
    dsp::FractionalDelay line[2];
    Pole high[2], low[2];
    dsp::Lfo wow;
    Knob feedback, dry, wet;
};
} // namespace ofx::rigchain
