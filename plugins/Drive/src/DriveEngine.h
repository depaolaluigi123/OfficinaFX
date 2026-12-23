// Officina Drive - multiband saturation engine. GPLv3.
//
// The input is oversampled 4x and (in 4-band mode) split by a Linkwitz-Riley 24 dB/oct crossover running at the
// oversampled rate. Each band goes through the selected shaper; only the *difference* between shaped and original
// band (times the band's post gain) is added to the dry signal. Therefore drive 0 and post 0 dB give an exact
// null (output = input delayed by the oversampler latency), and a band's drive can only change that band.
#pragma once

#include "DriveIds.h"
#include "SatKit.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/AlignedOversampler.h>
#include <ofx/dsp/Waveshaper.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace ofx::drive
{
struct Params
{
    int bands = kOneBand, shape = kTube;
    double crossover[3] = { 120.0, 800.0, 5000.0 };
    double drive[kMaxBands] = { 30.0, 0.0, 0.0, 0.0 };
    double postDb[kMaxBands] = { 0.0, 0.0, 0.0, 0.0 };
    double harmonics = 0.0, tone = 0.0, mix = 100.0, outDb = 0.0;
    bool autoGain = false, mono = false;
};

struct BlockResult
{
    float inPeak[2] = { 0.0f, 0.0f };
    float outPeak[2] = { 0.0f, 0.0f };
    float bandPeak[kMaxBands] = { 0.0f, 0.0f, 0.0f, 0.0f };
};

class DriveEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        oversampler.prepare (maxBlockSize, 2); // 4x, linear phase: the difference is added to the delayed input
        latency = oversampler.getLatencySamples();
        ringSize = maxBlockSize + latency + 8;
        for (auto& d : dry)
            d.assign ((size_t) ringSize, 0.0);
        for (auto& c : crossovers)
            c.prepare (fs * 4.0, 4);
        smooth = ofx::dsp::timeToCoefficient (20.0, fs);
        agCoeff = ofx::dsp::timeToCoefficient (300.0, fs);
        agSmooth = ofx::dsp::timeToCoefficient (150.0, fs);
        gainSmooth = ofx::dsp::timeToCoefficient (5.0, 4.0 * fs); // band gain smoothing runs at the 4x rate
        reset();
    }

    int getLatency() const noexcept { return latency; }

    void reset() noexcept
    {
        oversampler.reset();
        for (auto& c : crossovers)
            c.reset();
        for (int c = 0; c < 2; ++c)
        {
            std::fill (dry[c].begin(), dry[c].end(), 0.0);
            dc[c].reset();
            lowTilt[c].reset();
            highTilt[c].reset();
        }
        ringPos = 0;
        gOut = 1.0;
        inPower = outPower = 0.0;
        agGain = 1.0;
        for (auto& g : prevGain)
            g = 1.0;
        gainValid = false; // the band gains snap to their targets on the next block
    }

    void process (juce::AudioBuffer<float>& buffer, const Params& p, BlockResult& res) noexcept
    {
        const int n = buffer.getNumSamples();
        float* ptr[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
        const int nb = p.bands == kFourBands ? 4 : 1;
        updateFilters (p, nb);

        for (int i = 0; i < n; ++i)
        {
            double x[2] = { ofxsat::finiteOrZero (ptr[0][i]), ofxsat::finiteOrZero (ptr[1][i]) };
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            res.inPeak[0] = std::max (res.inPeak[0], (float) std::abs (x[0]));
            res.inPeak[1] = std::max (res.inPeak[1], (float) std::abs (x[1]));
            for (int c = 0; c < 2; ++c)
            {
                dry[c][(size_t) ((ringPos + i) % ringSize)] = x[c];
                ptr[c][i] = (float) x[c];
            }
        }

        juce::dsp::AudioBlock<float> block (ptr, 2, (size_t) n);
        auto up = oversampler.upsample (block);
        const size_t nUp = up.getNumSamples();

        // per-band constants (the gain follows its target with a per-sample one-pole: independent of the host block size)
        double gainNow[kMaxBands], aNow[kMaxBands], postNow[kMaxBands];
        for (int k = 0; k < nb; ++k)
        {
            const double d = std::clamp (p.drive[k] * 0.01, 0.0, 1.0);
            gainNow[k] = ofx::dsp::dbToGain (24.0 * d);
            aNow[k] = std::min (1.0, 8.0 * d);
            postNow[k] = ofx::dsp::dbToGain (p.postDb[k]);
        }
        if (! gainValid)
        {
            for (int k = 0; k < nb; ++k)
                prevGain[k] = gainNow[k];
            gainValid = true;
        }
        for (int k = nb; k < kMaxBands; ++k)
            prevGain[k] = gainNow[k] = 1.0;
        const double h = std::clamp (p.harmonics * 0.01, -1.0, 1.0);
        const double bias = h > 0.0 ? 0.5 * h : 0.0;
        const double oddMix = h < 0.0 ? -h : 0.0;
        const int shape = p.shape;
        const double shapeSlope = slopeAt (shape, bias);
        const double baseFn = shapeFn (shape, bias);

        for (size_t i = 0; i < nUp; ++i)
        {
            for (int k = 0; k < nb; ++k)
                prevGain[k] = gainNow[k] + gainSmooth * (prevGain[k] - gainNow[k]);
            for (int c = 0; c < 2; ++c)
            {
                float* u = up.getChannelPointer ((size_t) c);
                const double x = u[i];
                double bandsOut[kMaxBands];
                if (nb == 1)
                    bandsOut[0] = x;
                else
                    crossovers[c].process (x, bandsOut);
                double delta = 0.0;
                for (int k = 0; k < nb; ++k)
                {
                    const double g = prevGain[k];
                    const double b = bandsOut[k];
                    double y = b;
                    if (aNow[k] > 0.0)
                    {
                        const double v = b * g;
                        double s = shapeFn (shape, v + bias) - baseFn;
                        if (oddMix > 0.0)
                            s = (1.0 - oddMix) * s + oddMix * (0.5 * (shapeFn (shape, v) - shapeFn (shape, -v)));
                        s /= shapeSlope;
                        const double norm = shape <= kTransistor ? 1.0 / g : 1.0 / std::sqrt (g);
                        y = b + aNow[k] * (s * norm - b);
                    }
                    const double d = postNow[k] * y - b;
                    delta += d;
                    if (c == 0)
                        bandPeakUp[k] = std::max (bandPeakUp[k], std::abs (d));
                }
                u[i] = (float) delta;
            }
        }
        oversampler.downsample (up, block);
        for (int k = 0; k < nb; ++k)
        {
            res.bandPeak[k] = (float) bandPeakUp[k];
            bandPeakUp[k] = 0.0;
        }

        // ---- add to the aligned dry, tone tilt, auto gain, mix, output gain
        const double targetOut = ofx::dsp::dbToGain (p.outDb);
        const double mixV = std::clamp (p.mix * 0.01, 0.0, 1.0);
        const bool tilt = std::abs (p.tone) >= 0.5;
        for (int i = 0; i < n; ++i)
        {
            gOut = targetOut + smooth * (gOut - targetOut);
            const int idx = ((ringPos + i - latency) % ringSize + ringSize) % ringSize;
            double wet[2], d[2];
            for (int c = 0; c < 2; ++c)
            {
                d[c] = dry[c][(size_t) idx];
                double w = d[c] + dc[c].process (ptr[c][i]); // only the added distortion is DC-blocked: drive 0 stays an exact null
                if (tilt)
                    w = highTilt[c].process (lowTilt[c].process (w));
                wet[c] = w;
            }
            if (p.autoGain)
            {
                const double pin = 0.5 * (d[0] * d[0] + d[1] * d[1]);
                const double pout = 0.5 * (wet[0] * wet[0] + wet[1] * wet[1]);
                inPower = pin + agCoeff * (inPower - pin);
                outPower = pout + agCoeff * (outPower - pout);
                const double target = outPower > 1.0e-12 && inPower > 1.0e-12 ? std::clamp (std::sqrt (inPower / outPower), 0.05, 20.0) : 1.0;
                agGain = target + agSmooth * (agGain - target);
            }
            else
                agGain = 1.0;
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                const double w = wet[c] * agGain;
                o[c] = ofxsat::safetyClip ((d[c] + (w - d[c]) * mixV) * gOut);
            }
            if (p.mono)
                o[1] = o[0];
            ptr[0][i] = (float) o[0];
            ptr[1][i] = (float) o[1];
            res.outPeak[0] = std::max (res.outPeak[0], std::abs (ptr[0][i]));
            res.outPeak[1] = std::max (res.outPeak[1], std::abs (ptr[1][i]));
        }
        ringPos = (ringPos + n) % ringSize;
    }

private:
    static double shapeFn (int shape, double u) noexcept
    {
        switch (shape)
        {
            case kTube: return ofxsat::softCurve (u + 0.25, 0); // asymmetric knee; the offset is removed by the caller
            case kTape: return ofxsat::softCurve (u, 1);
            case kTransistor: return ofxsat::softCurve (u, 2);
            case kFuzz: return std::tanh (2.0 * u + 0.4);
            case kFold: return ofx::dsp::shapeSample (ofx::dsp::ShapeType::Foldback, u);
            default: return 0.3 * u + 0.7 * std::abs (u); // Rectify: mostly full-wave (octave up), DC removed later
        }
    }

    /** Small-signal slope of shapeFn at u = bias, so the linear gain stays 1. */
    static double slopeAt (int shape, double bias) noexcept
    {
        constexpr double e = 1.0e-4;
        if (shape == kRectify)
            return 0.3 + 0.7 * (bias >= 0.0 ? 1.0 : -1.0); // away from the kink
        const double s = (shapeFn (shape, bias + e) - shapeFn (shape, bias - e)) / (2.0 * e);
        return std::abs (s) < 1.0e-3 ? 1.0 : s;
    }

    void updateFilters (const Params& p, int nb)
    {
        double f[3] = { p.crossover[0], p.crossover[1], p.crossover[2] };
        f[1] = std::max (f[1], f[0] * 1.2);
        f[2] = std::max (f[2], f[1] * 1.2);
        if (nb == 4)
            for (auto& c : crossovers)
                for (int i = 0; i < 3; ++i)
                    if (std::abs (c.getFrequency (i) - f[i]) > 1.0e-6)
                        c.setFrequency (i, f[i]);
        const double t = 6.0 * p.tone * 0.01;
        const auto lo = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::LowShelf, fs, 500.0, 0.7, -t);
        const auto hi = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::HighShelf, fs, 2000.0, 0.7, t);
        for (int c = 0; c < 2; ++c)
        {
            lowTilt[c].setCoeffs (lo);
            highTilt[c].setCoeffs (hi);
            dc[c].r = std::exp (-ofxsat::kTwoPi * 5.0 / fs);
        }
    }

    double fs = 44100.0;
    int latency = 0, ringSize = 1, ringPos = 0;
    ofx::dsp::AlignedOversampler oversampler;
    ofx::dsp::Crossover crossovers[2];
    std::vector<double> dry[2];
    ofx::dsp::Biquad lowTilt[2], highTilt[2];
    ofxsat::DcBlock dc[2];
    double smooth = 0.99, gOut = 1.0, inPower = 0.0, outPower = 0.0, agGain = 1.0, agCoeff = 0.99, agSmooth = 0.99, gainSmooth = 0.99;
    bool gainValid = false;
    double prevGain[kMaxBands] = { 1.0, 1.0, 1.0, 1.0 };
    double bandPeakUp[kMaxBands] = { 0.0, 0.0, 0.0, 0.0 };
};
} // namespace ofx::drive
