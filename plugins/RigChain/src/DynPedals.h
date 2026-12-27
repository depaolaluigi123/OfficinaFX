// OfficinaFX Rig Chain - tuner, noise gate, compressor and boost. GPLv3.
#pragma once

#include "Pedal.h"

#include <ofx/dsp/PitchDetector.h>
#include <ofx/dsp/SvfFilter.h>

namespace ofx::rigchain
{
/** Tilt around 1 kHz: k = 0.5 is exactly flat, the ends are -/+ `range` dB (lows opposite). */
struct Tilt
{
    dsp::SvfFilter low[2], high[2];
    double last = -1.0;
    void prepare (double fs) noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            low[c].prepare (fs);
            high[c].prepare (fs);
        }
        last = -1.0;
    }
    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            low[c].reset();
            high[c].reset();
        }
        last = -1.0;
    }
    void set (double k, double range = 6.0) noexcept
    {
        if (k == last)
            return;
        last = k;
        const double db = (k - 0.5) * 2.0 * range;
        for (int c = 0; c < 2; ++c)
        {
            low[c].set (dsp::SvfFilter::Mode::LowShelf, 500.0, 0.6, -db);
            high[c].set (dsp::SvfFilter::Mode::HighShelf, 2000.0, 0.6, db);
        }
    }
    double process (int c, double x) noexcept { return high[c].process (low[c].process (x)); }
};

class TunerPedal : public Pedal
{
public:
    void prepare (double fs, int) override
    {
        detector.prepare (fs, {});
        gain.prepare (fs, 10.0);
        reset();
    }
    void reset() override
    {
        detector.reset();
        gain.reset();
        hz = 0.0f;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        gain.set (stepIndex (pedalInfo (Tuner).knobs[1], k[1]) == 1 ? 0.0 : 1.0);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            if (detector.push (0.5 * ((double) l[i] + r[i])))
                hz = detector.get().voiced ? (float) detector.get().hz : 0.0f;
            const float g = (float) gain.next();
            l[i] *= g;
            r[i] *= g;
        }
    }
    float tunerHz() const override { return hz; }

private:
    dsp::PitchDetector detector;
    Knob gain;
    float hz = 0.0f;
};

/** Downward gate, stereo linked, 6 dB of hysteresis, 1 ms attack, 30 ms hold. */
class NoiseGatePedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        attack = 1.0 - std::exp (-1.0 / (0.001 * fs));
        envDecay = std::exp (-1.0 / (0.010 * fs));
        holdSamples = (int) (0.030 * fs);
        reset();
    }
    void reset() override
    {
        env = gain = 0.0;
        hold = 0;
        open = false;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (NoiseGate);
        openLevel = dbGain (knobValue (info.knobs[0], k[0]));
        closeLevel = openLevel * 0.5;
        release = 1.0 - std::exp (-1.0 / (knobValue (info.knobs[1], k[1]) * 0.001 / 2.2 * fs));
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double in = std::max (std::abs ((double) l[i]), std::abs ((double) r[i]));
            env = std::max (in, env * envDecay);
            if (env >= openLevel)
                open = true;
            else if (env < closeLevel)
                open = false;
            if (env >= closeLevel && open)
                hold = holdSamples;
            else if (hold > 0)
                --hold;
            const double target = open || hold > 0 ? 1.0 : 0.0;
            gain += (target > gain ? attack : release) * (target - gain);
            if (gain < 1.0e-9)
                gain = 0.0;
            l[i] = (float) (l[i] * gain);
            r[i] = (float) (r[i] * gain);
        }
    }

private:
    double fs = 44100.0, env = 0.0, gain = 0.0, envDecay = 0.0, attack = 0.0, release = 0.0;
    double openLevel = 0.0, closeLevel = 0.0;
    int hold = 0, holdSamples = 0;
    bool open = false;
};

/** Sustain lowers the threshold (-10..-45 dB), 4:1, soft knee, half of the make-up added back. */
class CompressorPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        envDecay = std::exp (-1.0 / (0.005 * fs));
        release = 1.0 - std::exp (-1.0 / (0.150 * fs));
        tilt.prepare (fs);
        threshold.prepare (fs);
        level.prepare (fs);
        reset();
    }
    void reset() override
    {
        env = reduction = 0.0;
        tilt.reset();
        threshold.reset();
        level.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        threshold.set (-10.0 - 35.0 * k[0]);
        attack = 1.0 - std::exp (-1.0 / (knobValue (pedalInfo (Compressor).knobs[1], k[1]) * 0.001 * fs));
        tilt.set (k[2]);
        level.set ((k[3] - 0.5) * 24.0);
    }
    void process (float* l, float* r, int n) override
    {
        constexpr double ratio = 4.0, knee = 6.0, slope = 1.0 - 1.0 / ratio;
        for (int i = 0; i < n; ++i)
        {
            const double in = std::max (std::abs ((double) l[i]), std::abs ((double) r[i]));
            env = std::max (in, env * envDecay);
            const double t = threshold.next();
            const double over = 20.0 * std::log10 (env + 1.0e-9) - t;
            const double wanted = over <= -knee / 2 ? 0.0
                                  : over >= knee / 2 ? slope * over
                                                     : slope * (over + knee / 2) * (over + knee / 2) / (2.0 * knee);
            reduction += (wanted > reduction ? attack : release) * (wanted - reduction);
            const double g = dbGain (-reduction - t * slope * 0.5 + level.next());
            l[i] = (float) tilt.process (0, l[i] * g);
            r[i] = (float) tilt.process (1, r[i] * g);
        }
    }

private:
    double fs = 44100.0, env = 0.0, envDecay = 0.0, reduction = 0.0, attack = 0.0, release = 0.0;
    Knob threshold, level;
    Tilt tilt;
};

class BoostPedal : public Pedal
{
public:
    void prepare (double fs, int) override
    {
        gain.prepare (fs);
        tilt.prepare (fs);
    }
    void reset() override
    {
        gain.reset();
        tilt.reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        gain.set (dbGain (knobValue (pedalInfo (Boost).knobs[0], k[0])));
        tilt.set (k[1]);
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double g = gain.next();
            l[i] = (float) tilt.process (0, l[i] * g);
            r[i] = (float) tilt.process (1, r[i] * g);
        }
    }

private:
    Knob gain;
    Tilt tilt;
};
} // namespace ofx::rigchain
