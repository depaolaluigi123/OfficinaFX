// Officina Neural Amp - the compressor in front of the model and the noise gate. GPLv3.
#pragma once

#include <ofx/dsp/Ballistics.h>
#include <ofx/dsp/DelayLine.h>
#include <ofx/dsp/GainComputer.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/SmoothedParam.h>

#include <algorithm>
#include <cmath>

namespace ofx::neuralAmp
{
/** 4:1, 6 dB knee, 5 ms / 120 ms, peak detector shared by the two channels, make-up = the level knob only. */
class Compressor
{
public:
    void prepare (double sampleRate) noexcept
    {
        attack = dsp::timeToCoefficient (5.0, sampleRate);
        release = dsp::timeToCoefficient (120.0, sampleRate);
        makeUp.prepare (sampleRate, 20.0);
        mix.prepare (sampleRate, 10.0);
        reset();
    }

    void reset() noexcept
    {
        reductionDb = 0.0;
        makeUp.setCurrent (makeUp.getTarget());
        mix.setCurrent (mix.getTarget());
    }

    void setParameters (bool on, double thresholdDb, double levelDb) noexcept
    {
        threshold = thresholdDb;
        makeUp.setTarget (dsp::dbToGain (levelDb));
        mix.setTarget (on ? 1.0 : 0.0);
    }

    void process (float* l, float* r, int n) noexcept
    {
        if (mix.getTarget() == 0.0 && ! mix.isSmoothing())
        {
            reductionDb = 0.0;
            makeUp.setCurrent (makeUp.getTarget());
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            double peak = std::abs ((double) l[i]);
            if (r != nullptr)
                peak = std::max (peak, std::abs ((double) r[i]));
            const double target = dsp::compressorGainDb (dsp::gainToDb (peak), threshold, 4.0, 6.0);
            reductionDb = dsp::smoothGainDb (reductionDb, target, attack, release);
            const double g = 1.0 + mix.next() * (dsp::dbToGain (reductionDb) * makeUp.next() - 1.0);
            l[i] = (float) (l[i] * g);
            if (r != nullptr)
                r[i] = (float) (r[i] * g);
        }
    }

private:
    dsp::SmoothedParam makeUp, mix;
    double attack = 0.0, release = 0.0, threshold = 0.0, reductionDb = 0.0;
};

/** Gate keyed by the raw input and applied after the model: the gain is delayed by the model's latency.
    6 dB hysteresis, 1 ms opening, 50 ms hold, 120 ms closing. */
class NoiseGate
{
public:
    static constexpr int kMaxDelay = 8192;

    void prepare (double sampleRate) noexcept
    {
        openCoeff = dsp::timeToCoefficient (1.0, sampleRate);
        closeCoeff = dsp::timeToCoefficient (120.0, sampleRate);
        detectorRelease = dsp::timeToCoefficient (10.0, sampleRate);
        holdSamples = (int) (0.05 * sampleRate);
        delay.prepare (kMaxDelay);
        reset();
    }

    void reset() noexcept
    {
        envelope = 0.0;
        held = 0;
        open = false;
        gain = enabled ? 0.0 : 1.0;
        delay.reset();
        delayedFill = 0;
    }

    void setParameters (bool on, double thresholdDb) noexcept
    {
        enabled = on;
        openLevel = dsp::dbToGain (thresholdDb);
        closeLevel = dsp::dbToGain (thresholdDb - 6.0);
    }

    void setDelay (int samples) noexcept { delay.setDelay (samples); }

    /** Fills gains[0..n) from the raw input. */
    void analyse (const float* l, const float* r, float* gains, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            double peak = std::abs ((double) l[i]);
            if (r != nullptr)
                peak = std::max (peak, std::abs ((double) r[i]));
            envelope = peak > envelope ? peak : dsp::flushTiny (detectorRelease * envelope + (1.0 - detectorRelease) * peak);

            if (envelope >= openLevel)
            {
                open = true;
                held = holdSamples;
            }
            else if (open && envelope < closeLevel)
            {
                if (held > 0)
                    --held;
                else
                    open = false;
            }
            else
                held = holdSamples;

            const double target = ! enabled || open ? 1.0 : 0.0;
            const double c = target > gain ? openCoeff : closeCoeff;
            gain = c * gain + (1.0 - c) * target;
            if (std::abs (gain - target) < 1.0e-5)
                gain = target;

            // until the delay line has filled, the gain of the first sample stands for what came before
            if (delayedFill == 0)
                for (int k = 0; k < delay.getDelay(); ++k)
                    delay.process (gain);
            delayedFill = 1;
            gains[i] = (float) delay.process (gain);
        }
    }

private:
    dsp::DelayLine delay;
    double openCoeff = 0.0, closeCoeff = 0.0, detectorRelease = 0.0, openLevel = 0.0, closeLevel = 0.0, envelope = 0.0,
           gain = 1.0;
    int holdSamples = 0, held = 0, delayedFill = 0;
    bool enabled = false, open = false;
};
} // namespace ofx::neuralAmp
