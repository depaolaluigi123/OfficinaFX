// Officina Limiter - look-ahead brickwall gain computer and delay (no JUCE dependency).
//
// Signal flow of one stereo-linked limiter, everything per sample (dB domain for the gain):
//
//   peak (sample or 4x true peak) -> required reduction r[t] (<= 0 dB, soft knee)
//     -> minimum over the last (look + 1) values            m[t]
//     -> release smoothing (instant down, one-pole up)      s[t] <= m[t]
//     -> moving average over (look + 1) values              g[t]   (the "attack ramp")
//   output[t] = audio[t - D] * g[t],  D = look (+ 6 samples of true-peak group delay)
//
// Because every s[t - k] (k = 0 .. look) is <= min (r[t - look .. t]) <= r[t - look], the average g[t] is never
// above the reduction required by the sample that is leaving the delay line: the output cannot exceed
// the ceiling, whatever the release is.
#pragma once

#include <ofx/dsp/GainComputer.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/TruePeakDetector.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::limiter
{
class LookaheadLimiter
{
public:
    static constexpr double kTruePeakMarginDb = 0.1;
    static constexpr int kTruePeakDelay = 6; // samples: group delay of the 4x interpolator (24 taps at 4x)

    struct Config
    {
        int look = 64;            ///< look-ahead in samples (attack ramp length)
        bool truePeak = false;
        double ceilingDb = -0.3;
        double kneeDb = 0.0;
        double releaseMs = 30.0;
        int autoMode = 0;         ///< 0 off, 1 smooth, 2 fast (program dependent release)
        bool punchy = false;      ///< shorter release on short events
        double priority = 1.0;    ///< 0..1 share of the required reduction that is applied
    };

    /** Allocates. maxLook is the largest `look` that configure() will receive. */
    void prepare (double sampleRate, int maxLook)
    {
        fs = sampleRate;
        const int maxWin = maxLook + 2;
        int cap = 8;
        while (cap < maxWin + 2)
            cap <<= 1;
        dqMask = cap - 1;
        dqVal.assign ((size_t) cap, 0.0);
        dqIdx.assign ((size_t) cap, 0);
        boxMask = dqMask;
        box.assign ((size_t) cap, 0.0);

        int acap = 8;
        while (acap < maxLook + kTruePeakDelay + 4)
            acap <<= 1;
        audioMask = acap - 1;
        for (auto& a : audio)
            a.assign ((size_t) acap, 0.0);

        riseCoeff = 1.0 - std::exp (-1.0 / (0.3 * fs));
        fallCoeff = 1.0 - std::exp (-1.0 / (1.0 * fs));
        configured = false;
        reset();
    }

    void reset() noexcept
    {
        head = tail = 0;
        counter = 0;
        smoothed = 0.0;
        boxSum = 0.0;
        sustain = 0.0;
        lastGainDb = 0.0;
        coefTimer = 0;
        std::fill (dqVal.begin(), dqVal.end(), 0.0);
        std::fill (dqIdx.begin(), dqIdx.end(), 0);
        std::fill (box.begin(), box.end(), 0.0);
        for (auto& a : audio)
            std::fill (a.begin(), a.end(), 0.0);
        for (auto& d : tp)
            d.reset();
    }

    /** Block rate. Changing `look` or `truePeak` restarts the internal windows. */
    void configure (const Config& c) noexcept
    {
        if (configured && (c.look != cfg.look || c.truePeak != cfg.truePeak))
            reset();
        cfg = c;
        configured = true;
        win = cfg.look + 1;
        delay = cfg.look + (cfg.truePeak ? kTruePeakDelay : 0);
        const double knee = std::max (0.0, cfg.kneeDb);
        // with a knee the curve is quadratic over [T - knee/2, T + knee/2] and never rises above T
        // (4x true-peak estimation is good to about 0.1 dB, so true-peak mode keeps that much headroom)
        thresholdDb = cfg.ceilingDb - (cfg.truePeak ? kTruePeakMarginDb : 0.0);
        startLin = std::pow (10.0, (thresholdDb - 0.5 * knee) / 20.0);
        coefTimer = 0;
    }

    int getDelay() const noexcept { return delay; }
    double getGainDb() const noexcept { return lastGainDb; }

    /** In place: l/r in = current input, out = limited signal delayed by getDelay(). */
    void process (double& l, double& r) noexcept
    {
        const int64_t t = counter++;
        audio[0][(size_t) (t & audioMask)] = l;
        audio[1][(size_t) (t & audioMask)] = r;

        double peak = std::max (std::abs (l), std::abs (r));
        if (cfg.truePeak)
            peak = std::max (tp[0].process (l), tp[1].process (r));

        double req = 0.0;
        if (peak > startLin)
        {
            const double level = 20.0 * std::log10 (peak);
            req = ofx::dsp::compressorGainDb (level, thresholdDb, 1000.0, std::max (0.0, cfg.kneeDb));
            req = std::min (0.0, req) * cfg.priority;
        }

        // sliding minimum over `win` values
        while (tail > head && dqVal[(size_t) ((tail - 1) & dqMask)] >= req)
            --tail;
        dqVal[(size_t) (tail & dqMask)] = req;
        dqIdx[(size_t) (tail & dqMask)] = t;
        ++tail;
        while (dqIdx[(size_t) (head & dqMask)] <= t - win)
            ++head;
        const double m = dqVal[(size_t) (head & dqMask)];

        // program-dependent release
        if (--coefTimer <= 0)
        {
            coefTimer = 16;
            double factor = 1.0;
            if (cfg.autoMode == 1)
                factor = 1.0 + 3.0 * sustain;
            else if (cfg.autoMode == 2)
                factor = 0.25 + 1.0 * sustain;
            if (cfg.punchy)
                factor *= 0.5 + 0.5 * sustain;
            releaseCoeff = ofx::dsp::timeToCoefficient (std::max (0.05, cfg.releaseMs * factor), fs);
        }
        if (m < smoothed)
            smoothed = m;
        else
            smoothed = releaseCoeff * smoothed + (1.0 - releaseCoeff) * m;
        smoothed = ofx::dsp::flushTiny (smoothed);
        sustain += smoothed < -0.5 ? (1.0 - sustain) * riseCoeff : -sustain * fallCoeff;

        // moving average over `win` values (attack ramp)
        const double old = box[(size_t) ((t - win) & boxMask)];
        box[(size_t) (t & boxMask)] = smoothed;
        boxSum += smoothed - old;
        double avg = boxSum / (double) win;
        if (avg > -1.0e-9)
            avg = 0.0;
        lastGainDb = avg;
        const double g = avg == 0.0 ? 1.0 : std::pow (10.0, avg * 0.05);

        l = audio[0][(size_t) ((t - delay) & audioMask)] * g;
        r = audio[1][(size_t) ((t - delay) & audioMask)] * g;
    }

private:
    double fs = 44100.0;
    Config cfg;
    bool configured = false;
    int win = 1, delay = 0;
    double thresholdDb = -0.3, startLin = 1.0;

    std::vector<double> dqVal, box, audio[2];
    std::vector<int64_t> dqIdx;
    int dqMask = 0, boxMask = 0, audioMask = 0;
    int64_t head = 0, tail = 0, counter = 0;

    double smoothed = 0.0, boxSum = 0.0, sustain = 0.0, releaseCoeff = 0.0, lastGainDb = 0.0;
    double riseCoeff = 0.0, fallCoeff = 0.0;
    int coefTimer = 0;
    ofx::dsp::TruePeakDetector tp[2];
};
} // namespace ofx::limiter

