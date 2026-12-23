// Officina Analogizer - "analog feel" chain driven by one Intensity amount. All values are constants of this file. GPLv3.
//
//   1. transient rounding  (dual envelope 0.3 ms / 15 ms, smooth gain reduction, stereo linked)
//   2. low-order colour    (4x oversampled asymmetric soft saturator, 2nd harmonic dominant) + DC blocker
//   3. density             (level dependent lift of low-level detail, stereo linked)
//   4. tone                (high shelf 14 kHz, bell 100 Hz, presence bell 6.5 kHz)
//   5. output trim         (keeps the loudness of pink noise about unchanged)
// Every amount is a piecewise-linear function of the intensity (see tuning::amountsFor); intensity 0 is transparent.
#pragma once

#include "AnalogizerIds.h"
#include "SatKit.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Oversampler.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::analogizer
{
namespace tuning
{
    inline constexpr double kFastMs = 0.3, kSlowMs = 15.0;
    inline constexpr double kReductionScaleDb = 6.0;  ///< how quickly the reduction reaches its maximum
    inline constexpr double kGrAttackMs = 0.05, kGrReleaseMs = 2.5;

    inline constexpr double kDensitySmoothMs = 25.0;        ///< lift returns slowly ...
    inline constexpr double kDensityDropMs = 1.0;           ///< ... but disappears quickly when the level rises
    inline constexpr double kLevelAttackMs = 1.0, kLevelReleaseMs = 30.0;

    inline constexpr double kShelfHz = 14000.0, kShelfQ = 0.7071;
    inline constexpr double kBellHz = 100.0, kBellQ = 0.7;
    inline constexpr double kPresenceHz = 6500.0, kPresenceQ = 0.6;

    inline constexpr double kIntensitySmoothMs = 30.0;      ///< smoothing of the intensity parameter
    inline constexpr double kIntensitySnap = 1.0e-4;        ///< smoothed value snaps to the target within this distance
    inline constexpr int kChunk = 32;                       ///< samples per refresh of the amounts while the intensity moves
    inline constexpr double kWetRamp = 0.02;                ///< below this intensity the wet path is faded into the dry one (exact null at 0)

    /** Everything that depends on the intensity. */
    struct Amounts
    {
        double maxReductionDb, deadbandDb;
        double densityDb, densityCentreDb, densityWidthDb;
        double q;          ///< second-order term of the saturator (2nd harmonic)
        double k;          ///< inverse softness of the saturator (higher = earlier onset)
        double presenceDb, shelfDb, bellDb;
        double trimDb;     ///< tuned with the loudness test (pink noise, -18 dBFS RMS)
    };

    /** Anchors at intensity 0, 0.15, 0.5 and 1 (edit here). */
    inline constexpr double kAnchors[4] = { 0.0, 0.15, 0.5, 1.0 };
    inline constexpr Amounts kTable[4] = {
        //  maxRed deadband dens  centre width  q       k          presence shelf  bell  trim
        { 0.0,   5.0,  0.0, -32.0, 2.5, 0.0,    0.0,       0.0, 0.0,  0.0, 0.0 },
        { 1.5,   5.0,  0.8, -32.0, 2.5, 0.0239, 1.0 / 3.0, 0.0, -0.4, 0.3, 0.11 },
        { 3.0,   3.75, 2.0, -29.0, 3.5, 0.08,   1.0 / 2.0, 1.0, -1.5, 0.8, 0.0 },
        { 5.0,   2.5,  3.5, -26.0, 5.0, 0.24,   1.0 / 1.2, 2.0, -2.5, 1.5, 0.0 },
    };

    inline double lerp (double a, double b, double t) noexcept { return a + (b - a) * t; }

    /** Amounts for an intensity i in 0..1 (clamped). */
    inline Amounts amountsFor (double i) noexcept
    {
        i = std::clamp (i, 0.0, 1.0);
        int s = 0;
        while (s < 2 && i > kAnchors[s + 1])
            ++s;
        const double t = (i - kAnchors[s]) / (kAnchors[s + 1] - kAnchors[s]);
        const Amounts& a = kTable[s];
        const Amounts& b = kTable[s + 1];
        Amounts r {};
        r.maxReductionDb = lerp (a.maxReductionDb, b.maxReductionDb, t);
        r.deadbandDb = lerp (a.deadbandDb, b.deadbandDb, t);
        r.densityDb = lerp (a.densityDb, b.densityDb, t);
        r.densityCentreDb = lerp (a.densityCentreDb, b.densityCentreDb, t);
        r.densityWidthDb = lerp (a.densityWidthDb, b.densityWidthDb, t);
        r.q = lerp (a.q, b.q, t);
        r.k = lerp (a.k, b.k, t);
        r.presenceDb = lerp (a.presenceDb, b.presenceDb, t);
        r.shelfDb = lerp (a.shelfDb, b.shelfDb, t);
        r.bellDb = lerp (a.bellDb, b.bellDb, t);
        r.trimDb = lerp (a.trimDb, b.trimDb, t);
        return r;
    }
} // namespace tuning

class AnalogizerEngine
{
public:
    struct BlockResult
    {
        float inPeak[2] = { 0.0f, 0.0f };
        float outPeak[2] = { 0.0f, 0.0f };
        /** Change in dB per channel measured over the last completed ~20 ms window; negative = no signal/idle. */
        float changeDb[2] = { -200.0f, -200.0f };
        bool changeValid = false;
    };

    static constexpr int kOversampling = 4;

    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        maxBlock = std::max (1, maxBlockSize);
        oversampler.prepare (2, maxBlock, kOversampling, ofx::dsp::Oversampler::Filter::LinearPhaseFir);
        latency = oversampler.getLatencySamples();
        ringSize = maxBlock + latency + 8;
        for (auto& d : dry)
            d.assign ((size_t) ringSize, 0.0);
        windowSamples = std::max (1, (int) std::lround (0.02 * fs));

        fastCoeff = ofx::dsp::timeToCoefficient (tuning::kFastMs, fs);
        slowCoeff = ofx::dsp::timeToCoefficient (tuning::kSlowMs, fs);
        grAttack = ofx::dsp::timeToCoefficient (tuning::kGrAttackMs, fs);
        grRelease = ofx::dsp::timeToCoefficient (tuning::kGrReleaseMs, fs);
        levelAttack = ofx::dsp::timeToCoefficient (tuning::kLevelAttackMs, fs);
        levelRelease = ofx::dsp::timeToCoefficient (tuning::kLevelReleaseMs, fs);
        densityCoeff = ofx::dsp::timeToCoefficient (tuning::kDensitySmoothMs, fs);
        densityDrop = ofx::dsp::timeToCoefficient (tuning::kDensityDropMs, fs);
        intensityCoeff = ofx::dsp::timeToCoefficient (tuning::kIntensitySmoothMs, fs);
        activeStep = 1.0 / std::max (1.0, 0.01 * fs);

        for (int c = 0; c < 2; ++c)
            dc[c].prepare (fs, 4.0);
        reset();
        activeMix = 1.0;
    }

    int getLatency() const noexcept { return latency; }

    /** The next process() call snaps the smoothed intensity to its target (no ramp from a stale value). */
    void reset() noexcept
    {
        oversampler.reset();
        fastEnv = slowEnv = grSmooth = levelPower = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            shelfFilter[c].reset();
            bellFilter[c].reset();
            presenceFilter[c].reset();
            dc[c].reset();
            std::fill (dry[c].begin(), dry[c].end(), 0.0);
        }
        ringPos = 0;
        errSum[0] = errSum[1] = refSum[0] = refSum[1] = 0.0;
        windowCount = 0;
        needSnap = true;
    }

    /** Host transport reset: same state as right after prepare(). */
    void hostReset() noexcept
    {
        reset();
        activeMix = 1.0;
    }

    /** `intensityPercent` is the raw parameter (0..100). */
    void process (juce::AudioBuffer<float>& buffer, bool active, bool mono, double intensityPercent, BlockResult& result) noexcept
    {
        const int n = buffer.getNumSamples();
        float* l = buffer.getWritePointer (0);
        float* r = buffer.getWritePointer (1);
        const double target = std::clamp (ofxsat::finiteOrZero (intensityPercent) * 0.01, 0.0, 1.0);

        int pos = 0;
        while (pos < n)
        {
            int len = std::min (n - pos, maxBlock);
            if (needSnap)
            {
                intensity = target;
                refresh();
                wetCur = wetTarget;
                densitySmooth = amt.densityDb;
                needSnap = false;
            }
            else if (intensity != target)
            {
                // still moving: advance the one-pole over this chunk and refresh the amounts
                len = std::min (len, tuning::kChunk);
                intensity = target + std::pow (intensityCoeff, (double) len) * (intensity - target);
                if (std::abs (intensity - target) <= tuning::kIntensitySnap)
                    intensity = target;
                refresh();
            }
            float* ptr[2] = { l + pos, r + pos };
            processChunk (ptr, len, active, mono, result);
            pos += len;
        }
    }

private:
    /** Amounts, saturator constants, filter coefficients and trim for the current smoothed intensity.
        The filter states are left alone, so the coefficients can change at any time without clicks. */
    void refresh() noexcept
    {
        amt = tuning::amountsFor (intensity);

        satBypass = intensity <= 0.0;
        satK = std::max (amt.k, 1.0e-3);
        satT = std::clamp (amt.q / satK, 0.0, 0.9);
        satB = std::atanh (satT);
        satNorm = 1.0 / (satK * (1.0 - satT * satT));

        const auto shelf = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::HighShelf, fs, tuning::kShelfHz, tuning::kShelfQ, amt.shelfDb);
        const auto bell = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::Peak, fs, tuning::kBellHz, tuning::kBellQ, amt.bellDb);
        const auto presence = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::Peak, fs, tuning::kPresenceHz, tuning::kPresenceQ, amt.presenceDb);
        for (int c = 0; c < 2; ++c)
        {
            shelfFilter[c].setCoeffs (shelf);
            bellFilter[c].setCoeffs (bell);
            presenceFilter[c].setCoeffs (presence);
        }
        trim = ofx::dsp::dbToGain (amt.trimDb);
        wetTarget = std::min (1.0, intensity / tuning::kWetRamp);
    }

    void processChunk (float* const* ptr, int n, bool active, bool mono, BlockResult& result) noexcept
    {
        float* l = ptr[0];
        float* r = ptr[1];

        // ---- pass 1: sanitise, detect, apply gain reduction and density lift (base rate)
        for (int i = 0; i < n; ++i)
        {
            double x[2] = { ofxsat::finiteOrZero (l[i]), ofxsat::finiteOrZero (r[i]) };
            if (mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            result.inPeak[0] = std::max (result.inPeak[0], (float) std::abs (x[0]));
            result.inPeak[1] = std::max (result.inPeak[1], (float) std::abs (x[1]));

            // delayed dry copy (aligned with the oversampler latency)
            for (int c = 0; c < 2; ++c)
                dry[c][(size_t) ringPos] = x[c];

            const double detect = std::max (std::abs (x[0]), std::abs (x[1]));
            fastEnv = detect + fastCoeff * (fastEnv - detect);
            slowEnv = detect + slowCoeff * (slowEnv - detect);
            if (fastEnv < 1.0e-30) fastEnv = 0.0;
            if (slowEnv < 1.0e-30) slowEnv = 0.0;

            double targetGr = 0.0;
            if (fastEnv > slowEnv * 1.0 + 1.0e-9)
            {
                const double excessDb = 20.0 * std::log10 (fastEnv / (slowEnv + 1.0e-9));
                const double above = excessDb - amt.deadbandDb;
                if (above > 0.0)
                    targetGr = amt.maxReductionDb * (1.0 - std::exp (-above / tuning::kReductionScaleDb));
            }
            grSmooth = targetGr > grSmooth ? targetGr + grAttack * (grSmooth - targetGr)
                                           : targetGr + grRelease * (grSmooth - targetGr);
            if (grSmooth < 1.0e-9) grSmooth = 0.0;

            const double power = x[0] * x[0] * 0.5 + x[1] * x[1] * 0.5;
            levelPower = power + (power > levelPower ? levelAttack : levelRelease) * (levelPower - power);
            if (levelPower < 1.0e-30)
                levelPower = 0.0;
            const double levelDb = ofx::dsp::powerToDb (levelPower);
            const double lift = amt.densityDb / (1.0 + std::exp ((levelDb - amt.densityCentreDb) / amt.densityWidthDb));
            densitySmooth = lift + (lift < densitySmooth ? densityDrop : densityCoeff) * (densitySmooth - lift);

            const double g = ofx::dsp::dbToGain (densitySmooth - grSmooth);
            l[i] = (float) (x[0] * g);
            r[i] = (float) (x[1] * g);
            ringPos = (ringPos + 1) % ringSize;
        }

        // ---- pass 2: saturator at 4x:  y = (tanh (k x + b) - t) / (k (1 - t^2)),  t = q / k,  b = atanh (t)
        juce::dsp::AudioBlock<float> block (ptr, 2, (size_t) n);
        auto up = oversampler.upsample (block);
        if (! satBypass)
        {
            const size_t nUp = up.getNumSamples();
            for (int c = 0; c < 2; ++c)
            {
                float* u = up.getChannelPointer ((size_t) c);
                for (size_t i = 0; i < nUp; ++i)
                    u[i] = (float) ((std::tanh (satK * (double) u[i] + satB) - satT) * satNorm);
            }
        }
        oversampler.downsample (block);

        // ---- pass 3: DC block, tone, trim, crossfade with the delayed dry signal, measurement
        const double activeTarget = active ? 1.0 : 0.0;
        const double wetStep = (wetTarget - wetCur) / (double) n;
        // index of the delayed dry sample for output i: the ring was written up to ringPos-1 for this chunk
        for (int i = 0; i < n; ++i)
        {
            activeMix += std::clamp (activeTarget - activeMix, -activeStep, activeStep);
            wetCur += wetStep;
            const double w = activeMix * std::clamp (wetCur, 0.0, 1.0);
            const int idx = ((ringPos - n + i - latency) % ringSize + ringSize) % ringSize;
            double wet[2], dryDelayed[2];
            for (int c = 0; c < 2; ++c)
            {
                double y = dc[c].process (ptr[c][i]);
                y = presenceFilter[c].process (bellFilter[c].process (shelfFilter[c].process (y))) * trim;
                wet[c] = y;
                dryDelayed[c] = dry[c][(size_t) idx];
            }
            for (int c = 0; c < 2; ++c)
            {
                const double out = w >= 1.0 ? wet[c] : w <= 0.0 ? dryDelayed[c] : w * wet[c] + (1.0 - w) * dryDelayed[c];
                ptr[c][i] = (float) out;
                errSum[c] += (out - dryDelayed[c]) * (out - dryDelayed[c]);
                refSum[c] += dryDelayed[c] * dryDelayed[c];
            }
            if (mono)
                ptr[1][i] = ptr[0][i];
            result.outPeak[0] = std::max (result.outPeak[0], std::abs (ptr[0][i]));
            result.outPeak[1] = std::max (result.outPeak[1], std::abs (ptr[1][i]));

            if (++windowCount >= windowSamples)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double ref = refSum[c] / windowCount;
                    if (ref > 1.0e-9) // louder than about -90 dBFS RMS
                        result.changeDb[c] = (float) std::max ((double) result.changeDb[c], 20.0 * std::log10 (1.0 + std::sqrt (errSum[c] / refSum[c])));
                    errSum[c] = refSum[c] = 0.0;
                }
                result.changeValid = true;
                windowCount = 0;
            }
        }
        wetCur = wetTarget;
    }

    double fs = 44100.0;
    ofx::dsp::Oversampler oversampler;
    int maxBlock = 512, latency = 0, ringSize = 1, ringPos = 0, windowSamples = 1, windowCount = 0;
    std::vector<double> dry[2];
    double fastCoeff = 0, slowCoeff = 0, grAttack = 0, grRelease = 0, levelAttack = 0, levelRelease = 0, densityCoeff = 0, densityDrop = 0;
    double fastEnv = 0, slowEnv = 0, grSmooth = 0, levelPower = 0, densitySmooth = 0;
    double activeMix = 1.0, activeStep = 0.01, trim = 1.0;
    double errSum[2] = { 0, 0 }, refSum[2] = { 0, 0 };
    ofx::dsp::Biquad shelfFilter[2], bellFilter[2], presenceFilter[2];
    ofxsat::DcBlock dc[2];

    // intensity state
    double intensityCoeff = 0.0, intensity = 0.0;
    bool needSnap = true;
    tuning::Amounts amt = tuning::amountsFor (0.0);
    bool satBypass = true;
    double satK = 1.0, satT = 0.0, satB = 0.0, satNorm = 1.0;
    double wetTarget = 0.0, wetCur = 0.0;
};
} // namespace ofx::analogizer
