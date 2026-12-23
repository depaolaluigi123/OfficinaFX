// Officina Console Saturation - console channel colour / tube-amp stage engine. GPLv3.
//
//   trim -> high-pass -> bass lift -> [bright pre-emphasis] -> 2x oversampled drive stage
//        -> [bright de-emphasis] -> model colour EQ (warm / tube tone) -> output trim -> channel variation
//        -> noise -> crosstalk -> spread -> mix with the (latency aligned) dry signal.
//   Drive stage: y = C * (f (x / C + bias) - f (bias)) with f (u) = u / (1 + |u|^p)^(1/p); the ceiling C falls
//   from +60 dB above its final value (drive 0, so the stage is transparent) to the model's ceiling (drive 100).
#pragma once

#include "ConsoleSaturationIds.h"
#include "SatKit.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Oversampler.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace ofx::consolesaturation
{
struct Params
{
    int model = kClean, style = kSubtle;
    double drive = 0.0, inputDb = 0.0, outputDb = 0.0, noise = 0.0, crosstalkDb = -40.0, variation = 0.0;
    double highPass = 0.0, toneLow = 0.0, toneHigh = 0.0, bassLift = 0.0, spread = 0.0, mix = 100.0;
    bool mono = false;
};

struct BlockResult
{
    float inPeak[2] = { 0.0f, 0.0f };
    float outPeak[2] = { 0.0f, 0.0f };
    float driveDb = -200.0f;
};

class ConsoleSaturationEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        oversampler.prepare (2, maxBlockSize, 2, ofx::dsp::Oversampler::Filter::LinearPhaseFir);
        latency = oversampler.getLatencySamples();
        ringSize = maxBlockSize + latency + 8;
        for (auto& d : dry)
            d.assign ((size_t) ringSize, 0.0);
        smooth = ofx::dsp::timeToCoefficient (20.0, fs);
        ceilSmooth = ofx::dsp::timeToCoefficient (5.0, 2.0 * fs); // ceiling smoothing runs at the 2x rate
        noiseLp[0].setCutoff (9000.0, fs);
        noiseLp[1].setCutoff (9000.0, fs);
        reset();
    }

    int getLatency() const noexcept { return latency; }

    void reset() noexcept
    {
        oversampler.reset();
        for (int c = 0; c < 2; ++c)
        {
            hp[c].reset();
            lift[c].reset();
            pre[c].reset();
            post[c].reset();
            eq1[c].reset();
            eq2[c].reset();
            eq3[c].reset();
            std::fill (dry[c].begin(), dry[c].end(), 0.0);
            noiseLp[c].reset();
            dc[c].reset();
        }
        ringPos = 0;
        gIn = gOut = 1.0;
        ceilingPrev = 1.0;
        ceilingValid = false; // the ceilings snap to their targets on the next block
    }

    void process (juce::AudioBuffer<float>& buffer, const Params& p, BlockResult& res) noexcept
    {
        const int n = buffer.getNumSamples();
        float* ptr[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
        updateFilters (p);
        const double targetIn = ofx::dsp::dbToGain (p.inputDb);
        const double targetOut = ofx::dsp::dbToGain (p.outputDb);
        const bool bright = p.model == kBright;
        const bool useHp = p.highPass >= kHighPassMin;
        const bool useLift = p.bassLift > 0.5;

        for (int i = 0; i < n; ++i)
        {
            double x[2] = { ofxsat::finiteOrZero (ptr[0][i]), ofxsat::finiteOrZero (ptr[1][i]) };
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            res.inPeak[0] = std::max (res.inPeak[0], (float) std::abs (x[0]));
            res.inPeak[1] = std::max (res.inPeak[1], (float) std::abs (x[1]));
            for (int c = 0; c < 2; ++c)
                dry[c][(size_t) ((ringPos + i) % ringSize)] = x[c];
            gIn = targetIn + smooth * (gIn - targetIn);
            for (int c = 0; c < 2; ++c)
            {
                double v = x[c] * gIn;
                if (useHp)
                    v = hp[c].process (v);
                if (useLift)
                    v = lift[c].process (v);
                if (bright)
                    v = pre[c].process (v);
                ptr[c][i] = (float) v;
            }
        }

        // ---- drive stage at 2x
        juce::dsp::AudioBlock<float> block (ptr, 2, (size_t) n);
        auto up = oversampler.upsample (block);
        const double endCeiling = ceilingGain (p, 0);
        const double endCeilingR = ceilingGain (p, 1);
        const size_t nUp = up.getNumSamples();
        const int knee = kneeOf (p.model);
        const double bias = biasOf (p);
        const double fb = ofxsat::softCurve (bias, knee);
        const double invSlope = 2.0e-4 / (ofxsat::softCurve (bias + 1.0e-4, knee) - ofxsat::softCurve (bias - 1.0e-4, knee)); // unity small-signal gain
        if (! ceilingValid)
        {
            prevCeiling[0] = endCeiling;
            prevCeiling[1] = endCeilingR;
            ceilingValid = true;
        }
        double maxU = 0.0;
        // the ceiling follows its target with a per-sample one-pole, so the result does not depend on the host block size
        for (size_t i = 0; i < nUp; ++i)
        {
            for (int c = 0; c < 2; ++c)
            {
                const double target = c == 0 ? endCeiling : endCeilingR;
                prevCeiling[c] = target + ceilSmooth * (prevCeiling[c] - target);
                const double ceiling = prevCeiling[c];
                float* u = up.getChannelPointer ((size_t) c);
                const double v = u[i] / ceiling;
                maxU = std::max (maxU, std::abs (v));
                u[i] = (float) ((ofxsat::softCurve (v + bias, knee) - fb) * invSlope * ceiling);
            }
        }
        res.driveDb = std::max (res.driveDb, (float) ofx::dsp::gainToDb (maxU));
        oversampler.downsample (block);

        // ---- colour EQ, trim, variation, noise, crosstalk, spread, mix
        const double variationV = p.variation * 0.01;
        const double gv[2] = { 1.0 + 0.025 * variationV, 1.0 - 0.025 * variationV };
        const double noiseGain = noiseAmount (p);
        const double noiseNorm = 1.0 / (0.577 * std::sqrt ((1.0 - noiseLp[0].a) / (1.0 + noiseLp[0].a)));
        const double xk = p.crosstalkDb <= kCrosstalkOff ? 0.0 : ofx::dsp::dbToGain (p.crosstalkDb);
        const double xNorm = 1.0 / (1.0 + xk);
        const double side = 1.0 + p.spread * 0.01;
        const double mixV = std::clamp (p.mix * 0.01, 0.0, 1.0);
        const bool eqOn = p.model == kWarm || p.model == kTubeAmp;
        const int outCh = p.mono ? 1 : 2;
        for (int i = 0; i < n; ++i)
        {
            gOut = targetOut + smooth * (gOut - targetOut);
            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                double v = ptr[c][i];
                if (bright)
                    v = post[c].process (v);
                if (eqOn)
                    v = eq3[c].process (eq2[c].process (eq1[c].process (v)));
                v = dc[c].process (v);
                y[c] = v * gOut * (p.mono ? 1.0 : gv[c]);
            }
            if (noiseGain > 0.0)
                for (int c = 0; c < outCh; ++c)
                    y[c] += noiseGain * noiseLp[c].process (rng.white()) * noiseNorm;
            if (xk > 0.0 && ! p.mono)
            {
                const double a = (y[0] + xk * y[1]) * xNorm, b = (y[1] + xk * y[0]) * xNorm;
                y[0] = a;
                y[1] = b;
            }
            if (p.spread > 0.5 && ! p.mono)
            {
                const double m = 0.5 * (y[0] + y[1]), s = 0.5 * (y[0] - y[1]) * side;
                y[0] = m + s;
                y[1] = m - s;
            }
            const int idx = ((ringPos + i - latency) % ringSize + ringSize) % ringSize;
            for (int c = 0; c < 2; ++c)
            {
                const double d = dry[c][(size_t) idx];
                const double o = mixV >= 1.0 ? y[c] : d + (y[c] - d) * mixV;
                ptr[c][i] = (float) ofxsat::safetyClip (o);
            }
            if (p.mono)
                ptr[1][i] = ptr[0][i];
            res.outPeak[0] = std::max (res.outPeak[0], std::abs (ptr[0][i]));
            res.outPeak[1] = std::max (res.outPeak[1], std::abs (ptr[1][i]));
        }
        ringPos = (ringPos + n) % ringSize;
    }

private:
    static int kneeOf (int model) noexcept { return model == kClean ? 1 : model == kBright ? 2 : 0; }

    static double biasOf (const Params& p) noexcept
    {
        static constexpr double asym[4] = { 0.0, 0.10, 0.02, 0.28 };
        return asym[std::clamp (p.model, 0, 3)] + (p.style == kStrong ? 0.05 : 0.0);
    }

    double ceilingGain (const Params& p, int channel) const noexcept
    {
        static constexpr double cMin[4] = { -2.0, -5.0, -4.0, -8.0 };
        const double d = std::clamp (p.drive * 0.01, 0.0, 1.0);
        double db = cMin[std::clamp (p.model, 0, 3)] + (p.style == kStrong ? -4.0 : 0.0) + 60.0 * std::pow (1.0 - d, 1.5);
        db += (channel == 0 ? 1.0 : -1.0) * 1.5 * p.variation * 0.01; // component tolerance
        return ofx::dsp::dbToGain (db);
    }

    double noiseAmount (const Params& p) const noexcept
    {
        if (p.noise <= 0.0)
            return 0.0;
        return ofx::dsp::dbToGain (-100.0 + 0.4 * p.noise + (p.model == kTubeAmp ? 6.0 : 0.0));
    }

    void updateFilters (const Params& p)
    {
        using ofx::dsp::BiquadType;
        using ofx::dsp::makeBiquadCoeffs;
        const double d = std::clamp (p.drive * 0.01, 0.0, 1.0);
        const auto hpc = makeBiquadCoeffs (BiquadType::HighPass, fs, std::clamp (p.highPass, 20.0, 120.0), 0.7071);
        const auto lc = makeBiquadCoeffs (BiquadType::LowShelf, fs, 90.0, 0.7, 4.0 * p.bassLift * 0.01);
        const auto prc = makeBiquadCoeffs (BiquadType::HighShelf, fs, 4000.0, 0.7, 6.0);
        const auto poc = makeBiquadCoeffs (BiquadType::HighShelf, fs, 4000.0, 0.7, -6.0);
        ofx::dsp::BiquadCoeffs c1, c2, c3;
        if (p.model == kWarm)
        {
            c1 = makeBiquadCoeffs (BiquadType::Peak, fs, 160.0, 0.8, 1.5 * d);
            c2 = makeBiquadCoeffs (BiquadType::HighShelf, fs, 9000.0, 0.7, -1.5 * d);
        }
        else if (p.model == kTubeAmp)
        {
            c1 = makeBiquadCoeffs (BiquadType::LowShelf, fs, 120.0, 0.7, p.toneLow);
            c2 = makeBiquadCoeffs (BiquadType::HighShelf, fs, 3500.0, 0.7, p.toneHigh);
            c3 = makeBiquadCoeffs (BiquadType::Peak, fs, 2200.0, 0.8, 1.0 * d); // gentle presence
        }
        for (int c = 0; c < 2; ++c)
        {
            hp[c].setCoeffs (hpc);
            lift[c].setCoeffs (lc);
            pre[c].setCoeffs (prc);
            post[c].setCoeffs (poc);
            eq1[c].setCoeffs (c1);
            eq2[c].setCoeffs (c2);
            eq3[c].setCoeffs (c3);
            dc[c].r = std::exp (-ofxsat::kTwoPi * 4.0 / fs);
        }
    }

    double fs = 44100.0;
    int latency = 0, ringSize = 1, ringPos = 0;
    ofx::dsp::Oversampler oversampler;
    std::vector<double> dry[2];
    ofx::dsp::Biquad hp[2], lift[2], pre[2], post[2], eq1[2], eq2[2], eq3[2];
    ofxsat::DcBlock dc[2];
    ofxsat::OnePoleLp noiseLp[2];
    ofxsat::Rng rng { 0x5eed1234u };
    double smooth = 0.99, gIn = 1.0, gOut = 1.0, ceilingPrev = 1.0;
    double prevCeiling[2] = { 1.0, 1.0 };
    double ceilSmooth = 0.99;
    bool ceilingValid = false;
};
} // namespace ofx::consolesaturation
