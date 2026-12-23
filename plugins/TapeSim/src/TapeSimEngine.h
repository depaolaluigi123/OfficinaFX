// Officina Tape Sim - tape machine engine. GPLv3. All DSP written from public techniques:
//   * record emphasis / replay de-emphasis: first-order sections whose time constants are the public IEC/NAB values
//     (the replay section is the exact digital inverse of the record section, so the linear path cancels)
//   * saturation: soft "tape" curve u / (1 + |u|^p)^(1/p) with a one-sample memory of its own error
//     (hysteresis-like lag), 4x oversampled, run on the emphasised signal so that high frequencies saturate first
//   * head bump (peaking filter, speed dependent), bias dependent HF tilt, speed/type dependent HF loss
//   * wow and flutter (sine + smoothed noise) on a modulated delay line, modulation noise, drop-outs, hiss, crosstalk
//   * optional tape delay section with slap, feedback and four-head modes
#pragma once

#include "SatKit.h"
#include "TapeSimIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Oversampler.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace ofx::tapesim
{
struct Params
{
    int machine = kReel2, speed = kIps15, tapeType = kStandard, preEmphasis = kNab;
    double inputDb = 0.0, outputDb = 0.0;
    bool linkIO = false, outClip = false, mono = false;
    double bias = 0.0, saturation = 0.0, headroom = 12.0;
    double headBump = 0.0, hiss = 0.0, asperity = 0.0, crosstalk = 0.0;
    double wowDepth = 0.0, wowRate = 0.8, flutterDepth = 0.0, flutterRate = 9.0;
    double motorQ = 100.0, headQ = 100.0, tapeQ = 100.0;

    int delayMode = kDelayOff, delaySync = 0;
    double delayTimeL = 180.0, delayTimeR = 270.0, delayFeedback = 35.0, delayHP = 100.0, delayLP = 5000.0, delayWet = 0.0;
    double headLevelDb[kNumHeads] = { 0.0, -4.0, -8.0, -12.0 };
    double headPan[kNumHeads] = { -60.0, 60.0, -30.0, 30.0 };
    double headDistance[kNumHeads] = { 1.0, 2.0, 3.0, 4.0 };
    double bpm = 120.0;
};

struct BlockResult
{
    float inPeak[2] = { 0.0f, 0.0f };
    float outPeak[2] = { 0.0f, 0.0f };
    float fluxDb = -200.0f;
};

/** Beats per delay-sync choice index (0 = free). */
inline double syncBeats (int index) noexcept
{
    static constexpr double beats[] = { 0.0, 0.25, 0.5, 1.0 / 3.0, 0.75, 1.0, 1.5, 2.0, 4.0 };
    return beats[std::clamp (index, 0, 8)];
}

/** u / (1 + |u|^p)^(1/p) for the three knees used by the tape types (p = 1.5, 2, 3). Unit slope at 0, |y| < 1. */
inline double tapeCurve (double u, int kneeIndex) noexcept
{
    const double a = std::abs (u);
    switch (kneeIndex)
    {
        case 0: // p = 1.5
        {
            const double c = std::cbrt (1.0 + a * std::sqrt (a));
            return u / (c * c);
        }
        case 1: return u / std::sqrt (1.0 + a * a);
        default: return u / std::cbrt (1.0 + a * a * a);
    }
}

class TapeSimEngine
{
public:
    static constexpr double kBaseDelayMs = 8.0;

    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        maxBlock = maxBlockSize;
        oversampler.prepare (2, maxBlockSize, 4, ofx::dsp::Oversampler::Filter::LinearPhaseFir);
        baseDelay = (int) std::lround (kBaseDelayMs * 0.001 * fs);
        latency = oversampler.getLatencySamples() + baseDelay;
        for (int c = 0; c < 2; ++c)
        {
            wowLine[c].prepare (2 * baseDelay + 8);
            wowLine[c].setInterpolation (ofx::dsp::FractionalDelay::Interpolation::Hermite);
            echoLine[c].prepare ((int) (2.6 * fs) + 16);
            echoLine[c].setInterpolation (ofx::dsp::FractionalDelay::Interpolation::Hermite);
            dc[c].prepare (fs, 3.0);
        }
        smoothCoeff = ofx::dsp::timeToCoefficient (20.0, fs);
        ceilSmooth = ofx::dsp::timeToCoefficient (5.0, 4.0 * fs); // ceiling smoothing runs at the 4x rate
        wowNoise.setCutoff (0.5, fs);
        flutterNoise.setCutoff (6.0, fs);
        hissLp[0].setCutoff (8000.0, fs);
        hissLp[1].setCutoff (8000.0, fs);
        reset();
        gIn = ofx::dsp::dbToGain (0.0);
        gOut = 1.0;
        prevCeiling = ceilingGain (Params {});
        ceilingValid = false;
    }

    int getLatency() const noexcept { return latency; }

    void reset() noexcept
    {
        oversampler.reset();
        for (int c = 0; c < 2; ++c)
        {
            emph[c].reset();
            deemph[c].reset();
            bump[c].reset();
            shelf[c].reset();
            hfLoss[c].reset();
            wowLine[c].reset();
            echoLine[c].reset();
            dc[c].reset();
            memory[c] = 0.0;
            asperityLp[c].reset();
            hissLp[c].reset();
            hissHp[c] = 0.0;
            xtalk[c] = 0.0;
            delayHp[c].reset();
            delayLpF[c].reset();
            fbState[c] = 0.0;
        }
        wowPhase = flutterPhase = 0.0;
        wowNoise.reset();
        flutterNoise.reset();
        dropRemaining = 0;
        dropGain = 1.0;
        gIn = gOut = 1.0;
        ceilingValid = false; // the ceiling snaps to its target on the next block
    }

    void process (juce::AudioBuffer<float>& buffer, const Params& p, BlockResult& res) noexcept
    {
        const int n = buffer.getNumSamples();
        float* ptr[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

        updateFilters (p);
        const double targetIn = ofx::dsp::dbToGain (p.inputDb);
        const double targetOut = ofx::dsp::dbToGain (p.outputDb - (p.linkIO ? p.inputDb : 0.0));
        const bool satOn = p.saturation > 0.0;

        // ---- pass 1 (base rate): sanitise, mono, input gain, record emphasis
        for (int i = 0; i < n; ++i)
        {
            double x[2] = { ofxsat::finiteOrZero (ptr[0][i]), ofxsat::finiteOrZero (ptr[1][i]) };
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            res.inPeak[0] = std::max (res.inPeak[0], (float) std::abs (x[0]));
            res.inPeak[1] = std::max (res.inPeak[1], (float) std::abs (x[1]));
            gIn = targetIn + smoothCoeff * (gIn - targetIn);
            for (int c = 0; c < 2; ++c)
                ptr[c][i] = (float) emph[c].process (x[c] * gIn);
        }

        // ---- pass 2 (4x): saturation of the emphasised signal
        juce::dsp::AudioBlock<float> block (ptr, 2, (size_t) n);
        auto up = oversampler.upsample (block);
        if (satOn)
        {
            const double endCeiling = ceilingGain (p);
            const size_t nUp = up.getNumSamples();
            const int knee = p.tapeType == kLowOutput ? 0 : p.tapeType == kStandard ? 1 : 2;
            const double asym = p.tapeType == kLowOutput ? 0.10 : p.tapeType == kStandard ? 0.04 : 0.0;
            const double a = p.tapeType == kLowOutput ? 0.55 : p.tapeType == kStandard ? 0.40 : 0.25;
            const double fd = tapeCurve (asym, knee);
            if (! ceilingValid)
                prevCeiling = endCeiling;
            ceilingValid = true;
            double maxU = 0.0;
            // per-sample one-pole towards the target ceiling: independent of the host block size
            for (size_t i = 0; i < nUp; ++i)
            {
                prevCeiling = endCeiling + ceilSmooth * (prevCeiling - endCeiling);
                const double ceiling = prevCeiling;
                const double inv = 1.0 / ceiling;
                for (int c = 0; c < 2; ++c)
                {
                    float* u = up.getChannelPointer ((size_t) c);
                    const double v = u[i] * inv;
                    maxU = std::max (maxU, std::abs (v));
                    const double y = tapeCurve (v + a * memory[c] + asym, knee) - fd;
                    memory[c] = y - v;
                    u[i] = (float) (y * ceiling);
                }
            }
            res.fluxDb = std::max (res.fluxDb, (float) ofx::dsp::gainToDb (maxU));
        }
        else
        {
            prevCeiling = ceilingGain (p);
            ceilingValid = true;
            memory[0] = memory[1] = 0.0;
        }
        oversampler.downsample (block);

        // ---- pass 3 (base rate): replay chain, motion, noise, delay
        const double wowDev = 0.006 * p.wowDepth * 0.01 * qualityScale (p);
        const double flutDev = 0.003 * p.flutterDepth * 0.01 * qualityScale (p);
        const double wowAmp = std::min (0.85 * baseDelay, wowDev * fs / (ofxsat::kTwoPi * std::max (0.05, p.wowRate)));
        const double flutAmp = std::min (0.3 * baseDelay, flutDev * fs / (ofxsat::kTwoPi * std::max (1.0, p.flutterRate)));
        const double wowInc = ofxsat::kTwoPi * p.wowRate / fs, flutInc = ofxsat::kTwoPi * p.flutterRate / fs;
        const double wowNoiseNorm = 1.0 / (0.577 * std::sqrt ((1.0 - wowNoise.a) / (1.0 + wowNoise.a)));
        const double flutNoiseNorm = 1.0 / (0.577 * std::sqrt ((1.0 - flutterNoise.a) / (1.0 + flutterNoise.a)));
        const double hissGain = hissAmount (p);
        const double asperityDepth = 0.06 * p.asperity * 0.01 * (1.0 + (1.0 - p.tapeQ * 0.01));
        const double xk = 0.0632 * p.crosstalk * 0.01;
        const double dropRate = 1.2 * std::pow (1.0 - p.tapeQ * 0.01, 2.0);
        const double asperityNorm = 1.0 / (0.577 * std::sqrt ((1.0 - asperityLp[0].a) / (1.0 + asperityLp[0].a)));
        const double hissNorm = 1.0 / (0.577 * std::sqrt ((1.0 - hissLp[0].a) / (1.0 + hissLp[0].a)));
        const bool delayOn = p.delayMode != kDelayOff;
        const double modEcho = (0.00003 + 0.0003 * (p.wowDepth + p.flutterDepth) * 0.005) * fs;

        // delay timing
        double tL = p.delayTimeL, tR = p.delayTimeR;
        if (p.delaySync > 0)
        {
            const double base = syncBeats (p.delaySync) * 60000.0 / std::max (20.0, p.bpm);
            tR = base * (p.delayTimeR / std::max (1.0, p.delayTimeL));
            tL = base;
        }
        const double maxEcho = (double) echoLine[0].getMaxDelay() - 8.0;
        const double timeSamp[2] = { std::clamp (tL * 0.001 * fs, 8.0, maxEcho), std::clamp (tR * 0.001 * fs, 8.0, maxEcho) };
        const double fb = std::min (0.95, p.delayFeedback * 0.01) * (p.delayMode == kSlap ? 0.0 : 1.0);
        const double wetGain = p.delayWet * 0.01;
        double headGain[kNumHeads], panL[kNumHeads], panR[kNumHeads];
        for (int k = 0; k < kNumHeads; ++k)
        {
            headGain[k] = ofx::dsp::dbToGain (p.headLevelDb[k]);
            if (p.headLevelDb[k] <= -59.9)
                headGain[k] = 0.0;
            const double pan = std::clamp (p.headPan[k] * 0.01, -1.0, 1.0);
            panL[k] = std::min (1.0, 1.0 - pan);
            panR[k] = std::min (1.0, 1.0 + pan);
        }

        for (int i = 0; i < n; ++i)
        {
            gOut = targetOut + smoothCoeff * (gOut - targetOut);

            // shared transport modulation
            wowPhase += wowInc;
            flutterPhase += flutInc;
            if (wowPhase > ofxsat::kTwoPi) wowPhase -= ofxsat::kTwoPi;
            if (flutterPhase > ofxsat::kTwoPi) flutterPhase -= ofxsat::kTwoPi;
            const double wowSig = 0.8 * std::sin (wowPhase) + 0.4 * wowNoise.process (rng.white()) * wowNoiseNorm;
            const double flutSig = 0.8 * std::sin (flutterPhase) + 0.4 * flutterNoise.process (rng.white()) * flutNoiseNorm;
            const double mod = wowAmp * wowSig + flutAmp * flutSig;

            // drop-outs (shared by both channels: the tape is one object)
            if (dropRemaining <= 0 && dropRate > 0.0 && rng.uni() < dropRate / fs)
            {
                dropLen = dropRemaining = (int) ((0.008 + 0.032 * rng.uni()) * fs);
                dropDepth = ofx::dsp::dbToGain (-(3.0 + 11.0 * rng.uni()));
            }
            double dropMul = 1.0;
            if (dropRemaining > 0)
            {
                const double phase = 1.0 - (double) dropRemaining / (double) dropLen;
                dropMul = 1.0 - (1.0 - dropDepth) * 0.5 * (1.0 - std::cos (ofxsat::kTwoPi * phase));
                --dropRemaining;
            }

            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                double v = deemph[c].processInverse (ptr[c][i]);
                v = dc[c].process (v);
                if (useShelf)
                    v = shelf[c].process (v);
                if (useBump)
                    v = bump[c].process (v);
                v = hfLoss[c].process (v);
                v = wowLine[c].process (v, (double) baseDelay + mod);
                if (asperityDepth > 0.0)
                {
                    const double nz = asperityLp[c].process (rng.white()) * asperityNorm;
                    v *= 1.0 + asperityDepth * nz;
                }
                v *= dropMul;
                if (hissGain > 0.0)
                {
                    const double nz = hissLp[c].process (rng.white()) * hissNorm;
                    hissHp[c] += 0.004 * (nz - hissHp[c]); // 1st-order high-pass at ~30 Hz
                    v += hissGain * (nz - hissHp[c]);
                }
                y[c] = v;
            }
            if (xk > 0.0)
            {
                xtalk[0] += 0.5 * (y[1] - xtalk[0]);
                xtalk[1] += 0.5 * (y[0] - xtalk[1]);
                const double a = y[0] + xk * xtalk[0], b = y[1] + xk * xtalk[1];
                y[0] = a;
                y[1] = b;
            }

            // tape delay section: records the coloured signal, returns the repeats
            double wet[2] = { 0.0, 0.0 };
            for (int c = 0; c < 2; ++c)
            {
                double fbIn = 0.0;
                if (delayOn)
                {
                    const double t = timeSamp[c];
                    const double tm = std::max (1.0, t + modEcho * wowSig * (c == 0 ? 1.0 : -0.7));
                    if (p.delayMode == kMultiHead)
                    {
                        for (int k = 0; k < kNumHeads; ++k)
                        {
                            const double dk = std::clamp (p.headDistance[k] * tm, 2.0, maxEcho);
                            const double tap = echoLine[c].read (dk - 1.0);
                            wet[c] += tap * headGain[k] * (c == 0 ? panL[k] : panR[k]);
                            if (k == kNumHeads - 1)
                                fbIn = tap;
                        }
                    }
                    else
                    {
                        const double tap = echoLine[c].read (std::min (tm, maxEcho) - 1.0);
                        wet[c] = tap;
                        fbIn = tap;
                    }
                }
                double in = y[c];
                if (delayOn)
                    in += std::tanh (fbIn * fb);
                in = delayLpF[c].process (delayHp[c].process (in));
                echoLine[c].write (delayOn ? in : 0.0);
                echoLine[c].advance();
            }
            if (p.mono)
                wet[1] = wet[0];

            double out[2];
            for (int c = 0; c < 2; ++c)
            {
                double v = (y[c] + wetGain * (delayOn ? wet[c] : 0.0)) * gOut;
                if (p.outClip)
                {
                    const double a = std::abs(v);
                    if (a > 0.8)
                        v = (v < 0.0 ? -1.0 : 1.0) * (0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2));
                }
                out[c] = ofxsat::safetyClip (v);
            }
            if (p.mono)
                out[1] = out[0];
            for (int c = 0; c < 2; ++c)
            {
                ptr[c][i] = (float) out[c];
                res.outPeak[c] = std::max (res.outPeak[c], std::abs (ptr[c][i]));
            }
        }
    }

private:
    static double qualityScale (const Params& p) noexcept
    {
        const double machineScale = p.machine == kCassette ? 2.5 : p.machine == kReelMulti ? 1.2 : 1.0;
        return machineScale * (1.0 + 2.0 * (1.0 - p.motorQ * 0.01));
    }

    static int effectiveSpeed (const Params& p) noexcept
    {
        if (p.machine == kCassette)
            return kIps1_875;
        return p.speed == kIps1_875 ? kIps7_5 : p.speed;
    }

    double ceilingGain (const Params& p) const noexcept
    {
        const double s = std::clamp (p.saturation * 0.01, 0.0, 1.0);
        static constexpr double typeOffset[3] = { -3.0, 0.0, 6.0 };
        double db = (p.headroom - 24.0) + 60.0 * std::pow (1.0 - s, 1.5) + typeOffset[std::clamp (p.tapeType, 0, 2)]
                    + 0.1 * p.bias - 3.0 * (1.0 - p.tapeQ * 0.01);
        db = std::clamp (db, -30.0, 90.0);
        return ofx::dsp::dbToGain (db);
    }

    double hissAmount (const Params& p) const noexcept
    {
        if (p.hiss <= 0.0)
            return 0.0;
        static constexpr double speedOffset[4] = { 10.0, 4.0, 0.0, -4.0 };
        const int sp = effectiveSpeed (p);
        double db = -85.0 + 0.35 * p.hiss + speedOffset[sp] + (p.machine == kReelMulti ? 3.0 : 0.0)
                    + 8.0 * (1.0 - p.tapeQ * 0.01);
        return ofx::dsp::dbToGain (db);
    }

    void updateFilters (const Params& p)
    {
        static constexpr double tauNab[4] = { 120.0e-6, 50.0e-6, 50.0e-6, 17.5e-6 };
        static constexpr double tauIec[4] = { 70.0e-6, 70.0e-6, 35.0e-6, 17.5e-6 };
        static constexpr double bumpHz[4] = { 90.0, 38.0, 62.0, 110.0 };
        static constexpr double bumpMaxDb[3] = { 4.0, 5.0, 3.0 };
        static constexpr double hfBase[4] = { 13000.0, 20000.0, 34000.0, 40000.0 };
        static constexpr double hissFc[4] = { 6000.0, 8000.0, 9000.0, 10000.0 };
        static constexpr double typeHf[3] = { 0.55, 0.75, 1.0 };

        const int sp = effectiveSpeed (p);
        const double tau = (p.preEmphasis == kNab ? tauNab : tauIec)[sp];
        for (int c = 0; c < 2; ++c)
        {
            emph[c].design (tau, tau / 8.0, fs);
            deemph[c].b0 = emph[c].b0;
            deemph[c].b1 = emph[c].b1;
            deemph[c].a1 = emph[c].a1;
        }

        const double bumpDb = bumpMaxDb[std::clamp (p.machine, 0, 2)] * p.headBump * 0.01;
        useBump = bumpDb > 0.01;
        const auto bc = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::Peak, fs, bumpHz[sp], 1.0, bumpDb);

        useShelf = std::abs (p.bias) > 0.05;
        const auto sc = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::HighShelf, fs, 8000.0, 0.7, -0.06 * p.bias);

        const double qMin = std::min (p.headQ, p.tapeQ) * 0.01;
        double fc = hfBase[sp] * typeHf[std::clamp (p.tapeType, 0, 2)] * (0.3 + 0.7 * std::pow (qMin, 0.7));
        if (p.bias > 0.0)
            fc *= 1.0 - 0.006 * p.bias;
        fc = std::min (fc, 0.49 * fs);
        const auto lc = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::LowPass, fs, fc, 0.7071);

        const auto hp = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::HighPass, fs, std::clamp (p.delayHP, 20.0, 2000.0), 0.7071);
        const auto lp = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::LowPass, fs, std::clamp (p.delayLP, 500.0, 0.45 * fs), 0.7071);
        for (int c = 0; c < 2; ++c)
        {
            bump[c].setCoeffs (bc);
            shelf[c].setCoeffs (sc);
            hfLoss[c].setCoeffs (lc);
            delayHp[c].setCoeffs (hp);
            delayLpF[c].setCoeffs (lp);
        }
        hissLp[0].setCutoff (hissFc[sp], fs);
        hissLp[1].setCutoff (hissFc[sp], fs);
        asperityLp[0].setCutoff (2500.0, fs);
        asperityLp[1].setCutoff (2500.0, fs);
    }

    double fs = 44100.0;
    int maxBlock = 512, baseDelay = 0, latency = 0;
    ofx::dsp::Oversampler oversampler;
    ofxsat::Matched1 emph[2], deemph[2];
    ofx::dsp::Biquad bump[2], shelf[2], hfLoss[2], delayHp[2], delayLpF[2];
    bool useBump = false, useShelf = false;
    ofxsat::DcBlock dc[2];
    ofx::dsp::FractionalDelay wowLine[2], echoLine[2];
    ofxsat::OnePoleLp wowNoise, flutterNoise, asperityLp[2], hissLp[2];
    ofxsat::Rng rng { 0x1badf00du };
    double memory[2] = { 0.0, 0.0 };
    double hissHp[2] = { 0.0, 0.0 }, xtalk[2] = { 0.0, 0.0 }, fbState[2] = { 0.0, 0.0 };
    double wowPhase = 0.0, flutterPhase = 0.0;
    int dropRemaining = 0, dropLen = 1;
    double dropGain = 1.0, dropDepth = 1.0;
    double smoothCoeff = 0.99, gIn = 1.0, gOut = 1.0, prevCeiling = 1.0, ceilSmooth = 0.99;
    bool ceilingValid = false;
};
} // namespace ofx::tapesim
