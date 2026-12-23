// Record playback model. All noise is synthesised here (no recordings). GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ofx::vinylsim
{
struct Params
{
    int turntable = 0, cartridge = 1, humFreq = 0, riaa = 0, monitor = 0;
    float generation = 0, noise = 0, crackle = 0, clicks = 0, clicksDensity = 30, scratches = 0, scratchRate = 0.55f;
    float hum = 0, wowRate = 0.6f, wowDepth = 0, flutterRate = 9, flutterDepth = 0, arm = 0;
    float phaseDist = 0, pdLow = 200, pdHigh = 4000, amp = 100, needle = 100, cable = 100, duck = 0;
    float drive = 0, mix = 100, outGainDb = 0;
    bool stop = false;
};

class Rng
{
public:
    void seed (uint32_t v) noexcept { s = v != 0 ? v : 1u; }
    uint32_t next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni() noexcept { return (double) (next() >> 8) * (1.0 / 16777216.0); }
    double bi() noexcept { return uni() * 2.0 - 1.0; }
private:
    uint32_t s = 1;
};

class Engine
{
public:
    static constexpr int kBase = 4; ///< fixed delay of both paths = reported latency

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxD = (int) (1.6 * fs);
        for (size_t c = 0; c < 2; ++c)
        {
            wet[c].prepare (maxD);
            dry[c].prepare (kBase + 2);
        }
        reset();
    }

    void reset()
    {
        for (size_t c = 0; c < 2; ++c)
        {
            wet[c].reset();
            dry[c].reset();
            for (auto& b : bq[c]) b.reset();
            apState[c].fill (0.0);
            hiss[c] = crk[c] = 0.0;
            rng[c].seed (0x1234567u + 7919u * (uint32_t) c);
        }
        shared.seed (0x9e3779b9u);
        wowPh = flutPh = humPh = 0.0;
        rumble = 0.0;
        clickEnv = scrEnv = scrLp = 0.0;
        scrCount = 0.0;
        duckEnv = 0.0;
        stopPos = 0.0;
        extra = 0.0;
        wowA = flutA = 0.0;
        satA = 0.0;
    }

    /** Host reset: clears delays, filters and envelopes; random generators, LFO phases and coefficients are kept. */
    void clearAudio() noexcept
    {
        for (size_t c = 0; c < 2; ++c)
        {
            wet[c].reset();
            dry[c].reset();
            for (auto& b : bq[c]) b.reset();
            apState[c].fill (0.0);
            hiss[c] = crk[c] = 0.0;
        }
        rumble = 0.0;
        clickEnv = scrEnv = scrLp = 0.0;
        duckEnv = 0.0;
        stopPos = 0.0;
        extra = 0.0;
        wowA = flutA = 0.0;
        satA = 0.0;
    }

    void process (const Params& p, float* l, float* r, int n)
    {
        updateFilters (p);
        const float profile[3][3] = { { 0.5f, 0.5f, 0.15f }, { 1.0f, 1.0f, 1.0f }, { 1.8f, 1.6f, 2.5f } };
        const int tt = std::clamp (p.turntable, 0, 2);
        const double wowTarget = p.wowDepth / 100.0 * 0.008 * fs * profile[tt][0];
        const double flutTarget = p.flutterDepth / 100.0 * 0.0003 * fs * profile[tt][1];
        // noise, crackle, clicks, scratches and hum are linear gains (0 = off, 1 = 0 dB, the loudest)
        const double rumbleGain = profile[tt][2] * 0.05 * p.noise;
        const double hissAmp = 0.12 * p.noise;
        const double humAmp = p.hum * 0.1;
        const double humW = ofx::dsp::kTwoPi * (p.humFreq == 1 ? 60.0 : 50.0) / fs;
        // impulse rate x amplitude^2 grows as gain^2: the crackle level follows the dB control,
        // and quiet settings are also sparser
        const double crkRate = p.crackle * 1500.0 / fs;
        const double crkAmp = 0.05 * std::sqrt ((double) p.crackle);
        const double clkRate = (0.3 + p.clicksDensity / 100.0 * 12.0) / fs;
        const double clkAmp = p.clicks * 0.3;
        const double scrAmp = p.scratches * 0.25;
        const double scrPeriod = fs / std::clamp ((double) p.scratchRate, 0.05, 5.0);
        const double sat0 = p.drive / 100.0;
        const double satExtra = 0.05 * p.generation + 0.1 * p.arm / 100.0 + 0.15 * (100.0 - p.needle) / 100.0
                                + 0.2 * (100.0 - p.amp) / 100.0;
        const double m = std::clamp (p.mix / 100.0, 0.0, 1.0);
        const double og = ofx::dsp::dbToGain (p.outGainDb);
        const double wowW = ofx::dsp::kTwoPi * p.wowRate / fs, flutW = ofx::dsp::kTwoPi * p.flutterRate / fs;
        const double pdMix = p.phaseDist / 100.0;
        const double hissA = std::exp (-ofx::dsp::kTwoPi * 8000.0 / fs);
        const double rumA = std::exp (-ofx::dsp::kTwoPi * 30.0 / fs);
        const double envA = std::exp (-1.0 / (0.1 * fs)), clkD = std::exp (-1.0 / (0.0015 * fs));
        const double scrD = std::exp (-1.0 / (0.012 * fs)), scrA = std::exp (-ofx::dsp::kTwoPi * 3000.0 / fs);
        const double stopRate = 1.0 / (2.0 * fs), relA = std::exp (-1.0 / (0.3 * fs));
        const double smooth = 1.0 - std::exp (-1.0 / (0.05 * fs));
        const bool noiseOnly = p.monitor == 1;

        for (int i = 0; i < n; ++i)
        {
            // slow smoothing of modulation depth: no clicks when the control moves
            wowA += smooth * (wowTarget - wowA);
            flutA += smooth * (flutTarget - flutA);
            satA += smooth * (satExtra - satA);
            wowPh += wowW;  if (wowPh > ofx::dsp::kTwoPi) wowPh -= ofx::dsp::kTwoPi;
            flutPh += flutW; if (flutPh > ofx::dsp::kTwoPi) flutPh -= ofx::dsp::kTwoPi;
            const double mod = wowA * (1.0 + std::sin (wowPh) + 0.25 * std::sin (2.7 * wowPh))
                               + flutA * (1.0 + std::sin (flutPh));
            // stop effect: playback speed ramps to zero, delay accumulates (pitch falls), then silence
            if (p.stop) stopPos = std::min (1.0, stopPos + stopRate);
            else        stopPos = std::max (0.0, stopPos - 8.0 * stopRate);
            const double speed = 1.0 - stopPos;
            if (p.stop)  extra = std::min (1.2 * fs, extra + (1.0 - speed));
            else         extra *= relA;
            const double stopGain = speed * speed;
            const double delay = std::min ((double) (1.5 * fs), kBase + mod + extra);

            double in[2] = { (double) l[i], (double) r[i] };
            double wetOut[2], dryOut[2];
            for (size_t c = 0; c < 2; ++c)
            {
                double x = std::isfinite (in[c]) ? in[c] : 0.0;
                dryOut[c] = dry[c].process (x, kBase);
                double w = sat (x, sat0);
                for (size_t s = 0; s < kStages; ++s)
                    if (stageOn[s]) w = bq[c][s].process (w);
                w = sat (w, satA);
                if (pdMix > 0.0)
                {
                    double a = w;
                    for (size_t s = 0; s < kAp; ++s)
                    {
                        const double y = apC[s] * a + apState[c][s];
                        apState[c][s] = a - apC[s] * y;
                        a = y;
                    }
                    w += pdMix * (a - w);
                }
                wetOut[c] = wet[c].process (w, delay) * stopGain;
            }

            // ---- synthesised noise sources (independent of the input, except for ducking)
            const double rv = shared.bi();
            rumble = rumA * rumble + (1.0 - rumA) * rv;
            humPh += humW; if (humPh > ofx::dsp::kTwoPi) humPh -= ofx::dsp::kTwoPi;
            const double humV = humAmp * (std::sin (humPh) + 0.3 * std::sin (2.0 * humPh));
            if (clkAmp > 0.0 && shared.uni() < clkRate) clickEnv = clkAmp * (0.4 + 0.6 * shared.uni());
            if (scrAmp > 0.0)
            {
                scrCount += 1.0;
                if (scrCount >= scrPeriod) { scrCount = 0.0; scrEnv = scrAmp * (0.6 + 0.4 * shared.uni()); }
            }
            const double sn = shared.bi();
            scrLp = scrA * scrLp + (1.0 - scrA) * sn;
            const double clickV = clickEnv * shared.bi();
            const double scratchV = scrEnv * scrLp * 3.0;
            clickEnv *= clkD;
            scrEnv *= scrD;

            const double level = 0.5 * (std::abs (in[0]) + std::abs (in[1]));
            duckEnv = level > duckEnv ? level : envA * duckEnv + (1.0 - envA) * level;
            const double duckG = 1.0 - p.duck / 100.0 * std::min (1.0, duckEnv * 6.0);

            double outS[2];
            for (size_t c = 0; c < 2; ++c)
            {
                hiss[c] = hissA * hiss[c] + (1.0 - hissA) * rng[c].bi();
                double nz = hissAmp * hiss[c] * 3.0 + rumbleGain * rumble * 4.0;
                if (crkAmp > 0.0 && p.crackle > 0.0 && rng[c].uni() < crkRate)
                {
                    const double u = rng[c].uni();
                    crk[c] += (rng[c].next() & 1u ? 1.0 : -1.0) * u * u * crkAmp;
                }
                nz += crk[c];
                crk[c] *= 0.5;
                nz += humV + (c == 0 ? 1.0 : 0.75) * (clickV + scratchV);
                nz *= duckG;
                const double mixed = dryOut[c] + m * (wetOut[c] - dryOut[c]);
                outS[c] = (noiseOnly ? nz : mixed + nz) * og;
            }
            l[i] = finite ((float) outS[0]);
            r[i] = finite ((float) outS[1]);
        }
    }

private:
    static constexpr int kStages = 8, kAp = 6;

    static float finite (float v) noexcept { return std::isfinite (v) ? std::clamp (v, -16.0f, 16.0f) : 0.0f; }
    static double sat (double x, double a) noexcept
    {
        if (a <= 1.0e-9) return x;
        const double g = 1.0 + 4.0 * a;
        return std::tanh (g * x) / g;
    }

    void setStage (size_t s, bool on, const ofx::dsp::BiquadCoeffs& c)
    {
        stageOn[s] = on;
        if (on)
            for (size_t ch = 0; ch < 2; ++ch)
                bq[ch][s].setCoeffs (c);
    }

    void updateFilters (const Params& p)
    {
        using ofx::dsp::BiquadType;
        using ofx::dsp::makeBiquadCoeffs;
        const double top = 0.45 * fs;
        // generation / arm position: progressive HF loss
        const double lossA = std::clamp ((double) p.generation, 0.0, 3.0) * 0.6 + p.arm / 100.0 * 1.2;
        setStage (0, lossA > 0.0, makeBiquadCoeffs (BiquadType::LowPass, fs, std::min (top, 16000.0 / (1.0 + lossA * 1.5)), 0.6));
        const double nl = (100.0 - p.needle) / 100.0, cl = (100.0 - p.cable) / 100.0, al = (100.0 - p.amp) / 100.0;
        setStage (1, nl > 0.0, makeBiquadCoeffs (BiquadType::LowPass, fs, std::min (top, 18000.0 - 13000.0 * nl), 0.7));
        setStage (2, cl > 0.0, makeBiquadCoeffs (BiquadType::LowPass, fs, std::min (top, 18000.0 - 9000.0 * cl), 0.6));
        setStage (3, al > 0.0, makeBiquadCoeffs (BiquadType::HighPass, fs, 20.0 + 60.0 * al, 0.7));
        setStage (4, p.cartridge != 1, makeBiquadCoeffs (BiquadType::HighShelf, fs, 5000.0, 0.7, p.cartridge == 0 ? 2.5 : -2.5));
        setStage (5, p.cartridge == 2, makeBiquadCoeffs (BiquadType::LowShelf, fs, 150.0, 0.7, 1.0));
        setStage (6, p.riaa == 1, makeBiquadCoeffs (BiquadType::LowShelf, fs, 250.0, 0.7, 1.0));
        setStage (7, p.riaa == 1, makeBiquadCoeffs (BiquadType::HighShelf, fs, 9000.0, 0.7, -1.0));
        double lo = std::clamp ((double) p.pdLow, 20.0, 20000.0), hi = std::clamp ((double) p.pdHigh, 20.0, 20000.0);
        if (lo > hi) std::swap (lo, hi);
        hi = std::max (hi, lo * 1.01);
        for (int s = 0; s < kAp; ++s)
        {
            const double f = std::min (top, lo * std::pow (hi / lo, s / (double) (kAp - 1)));
            const double t = std::tan (ofx::dsp::kPi * f / fs);
            apC[(size_t) s] = (t - 1.0) / (t + 1.0);
        }
    }

    double fs = 44100.0;
    std::array<ofx::dsp::FractionalDelay, 2> wet, dry;
    std::array<std::array<ofx::dsp::Biquad, kStages>, 2> bq;
    std::array<bool, kStages> stageOn {};
    std::array<double, kAp> apC {};
    std::array<std::array<double, kAp>, 2> apState {};
    std::array<Rng, 2> rng;
    Rng shared;
    double hiss[2] = {}, crk[2] = {};
    double wowPh = 0, flutPh = 0, humPh = 0, rumble = 0, clickEnv = 0, scrEnv = 0, scrLp = 0, scrCount = 0;
    double duckEnv = 0, stopPos = 0, extra = 0, wowA = 0, flutA = 0, satA = 0;
};
} // namespace ofx::vinylsim
