// Officina Amp - signal blocks: gate, compressor, wah (base rate), pedals and head (oversampled rate), power stage
// aftermath (base rate). No JUCE here: plain C++ so the blocks can be tested on their own. State in double.
#pragma once

#include "AmpIds.h"
#include "AmpVoicing.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/SvfFilter.h>

#include <algorithm>
#include <cmath>


namespace ofx::amp
{
/** Control values are updated on a grid of this many base-rate samples (counted from the start of the stream), so
    the result never depends on the host block size. */
inline constexpr int kGrid = 32;

inline constexpr double kOutputLimit = 32.0; ///< the output never leaves +-32

inline double finiteOr (double x, double fallback = 0.0) noexcept
{
    return std::isfinite (x) ? x : fallback;
}

/** One-pole low-pass (also gives the complementary high-pass). */
struct Lp1
{
    double g = 1.0, y = 0.0;
    void set (double hz, double fs) noexcept { g = 1.0 - std::exp (-dsp::kTwoPi * std::min (hz, 0.45 * fs) / fs); }
    void reset() noexcept { y = 0.0; }
    double lp (double x) noexcept
    {
        y += g * (x - y);
        return y;
    }
    double hp (double x) noexcept { return x - lp (x); }
};

/** Exponential approach to a target, advanced once per grid tick. */
struct Smooth
{
    double v = 0.0, t = 0.0, a = 0.0;
    void prepare (double tauMs, double tickRateHz) noexcept { a = std::exp (-1.0 / (tauMs * 0.001 * tickRateHz)); }
    void snap (double x) noexcept { v = t = x; }
    void tick() noexcept
    {
        v = t + a * (v - t);
        if (std::abs (v - t) < 1.0e-7 * (1.0 + std::abs (t)))
            v = t;
    }
    bool moving() const noexcept { return v != t; }
};

// ================================================================================================ gate
/** Noise gate. Opens when the peak envelope passes the threshold; closes when the RMS envelope has been 6 dB under
    the threshold for the hold time (hysteresis). Gain: attack 1 ms, release 120 ms. */
class Gate
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        pkRel = dsp::timeToCoefficient (15.0, fs);
        pwC = dsp::timeToCoefficient (8.0, fs);
        attC = dsp::timeToCoefficient (1.0, fs);
        relC = dsp::timeToCoefficient (120.0, fs);
        holdSamples = (int) std::lround (0.040 * fs);
        reset();
    }
    void reset() noexcept
    {
        pk = pw = 0.0;
        open = false;
        hold = 0;
        gain = 1.0;
    }
    void setThresholdDb (double db) noexcept
    {
        thrOn = dsp::dbToGain (db);
        thrOff = thrOn * 0.5011872336272722; // -6 dB
    }
    /** `engaged` false: the gate opens at once and stays open (no effect). */
    double process (double x, bool engaged) noexcept
    {
        const double a = std::abs (x);
        pk = a > pk ? a : a + pkRel * (pk - a);
        pw = x * x + pwC * (pw - x * x);
        if (! engaged)
        {
            open = true;
            hold = holdSamples;
        }
        else if (! open)
        {
            if (pk > thrOn)
            {
                open = true;
                hold = holdSamples;
            }
        }
        else if (std::sqrt (2.0 * pw) >= thrOff)
            hold = holdSamples;
        else if (hold > 0)
            --hold;
        else
            open = false;
        const double target = open ? 1.0 : 0.0;
        gain = target + (open ? attC : relC) * (gain - target);
        if (! open && gain < 1.0e-6)
            gain = 0.0;
        if (open && gain > 1.0 - 1.0e-9)
            gain = 1.0;
        return x * gain;
    }
    bool isOpen() const noexcept { return open; }

private:
    double fs = 44100.0, pkRel = 0.99, pwC = 0.99, attC = 0.9, relC = 0.999, thrOn = 0.001, thrOff = 0.0005;
    double pk = 0.0, pw = 0.0, gain = 1.0;
    int holdSamples = 1764, hold = 0;
    bool open = false;
};

// ================================================================================================ compressor
/** Feed-forward compressor with a soft knee (log domain) and make-up gain. `amount` 0..1. */
class Compressor
{
public:
    void prepare (double sampleRate) noexcept
    {
        attC = dsp::timeToCoefficient (6.0, sampleRate);
        relC = dsp::timeToCoefficient (140.0, sampleRate);
        reset();
    }
    void reset() noexcept { red = 0.0; }
    void setAmount (double amount01) noexcept
    {
        const double a = std::clamp (amount01, 0.0, 1.0);
        thr = -6.0 - 34.0 * a;
        ratio = 2.0 + 4.0 * a;
        slope = 1.0 - 1.0 / ratio;
        makeup = 0.45 * (-thr) * slope;
    }
    double process (double x) noexcept
    {
        const double lvl = dsp::gainToDb (std::abs (x));
        const double over = lvl - thr;
        double gr = 0.0;
        if (over > 0.5 * knee)
            gr = over * slope;
        else if (over > -0.5 * knee)
        {
            const double t = over + 0.5 * knee;
            gr = slope * t * t / (2.0 * knee);
        }
        red = gr + (gr > red ? attC : relC) * (red - gr);
        return x * dsp::dbToGain (makeup - red);
    }

private:
    double attC = 0.99, relC = 0.999, thr = -20.0, ratio = 3.0, slope = 0.66, makeup = 0.0, knee = 10.0, red = 0.0;
};

// ================================================================================================ wah
/** Resonant band-pass wah, 350..2200 Hz on a log sweep, Q 3..6. In Auto mode the position follows the input envelope. */
class Wah
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        svf.prepare (fs);
        envAtt = dsp::timeToCoefficient (4.0, fs);
        envRel = dsp::timeToCoefficient (110.0, fs);
        reset();
    }
    void reset() noexcept
    {
        svf.reset();
        env = 0.0;
    }
    static double frequencyAt (double p) noexcept { return 350.0 * std::pow (2200.0 / 350.0, std::clamp (p, 0.0, 1.0)); }
    static double qAt (double p) noexcept { return 3.0 + 3.0 * std::clamp (p, 0.0, 1.0); }

    /** Called on the grid: p = sweep position 0..1. */
    void setPosition (double p) noexcept
    {
        pos = std::clamp (p, 0.0, 1.0);
        svf.set (dsp::SvfFilter::Mode::BandPass, frequencyAt (pos), qAt (pos));
    }
    /** Envelope in dB (peak equivalent) for the Auto mode, advanced per sample by trackEnvelope. */
    void trackEnvelope (double x) noexcept
    {
        const double a = std::abs (x);
        env = a > env ? a + envAtt * (env - a) : a + envRel * (env - a);
    }
    double getEnvelopeNorm() const noexcept { return std::clamp ((dsp::gainToDb (env) + 45.0) / 35.0, 0.0, 1.0); }
    double getPosition() const noexcept { return pos; }

    double process (double x) noexcept { return 1.7 * svf.process (x) + 0.12 * x; }

private:
    double fs = 44100.0, envAtt = 0.9, envRel = 0.999, env = 0.0, pos = 0.5;
    dsp::SvfFilter svf;
};

// ================================================================================================ pedals
/** Boost / Overdrive / Fuzz. Runs at the oversampled rate. drive and tone 0..1. */
class Pedals
{
public:
    void prepare (double osRate) noexcept
    {
        fs = osRate;
        reset();
    }
    void reset() noexcept
    {
        hpB.reset();
        lpO.reset();
        lpT.reset();
        envF = 0.0;
        lpF.reset();
        dcF.reset();
    }
    void setType (int t) noexcept { type = t; }
    int getType() const noexcept { return type; }

    /** Grid rate. */
    void set (double drive, double tone, double levelDb) noexcept
    {
        level = dsp::dbToGain (levelDb);
        switch (type)
        {
            case kPedalBoost:
                boostGain = dsp::dbToGain (18.0 * drive);
                hpB.set (85.0, fs);
                break;
            case kPedalOverdrive:
                odGain = 3.0 * std::pow (24.0, drive);
                lpO.set (720.0, fs);
                lpT.set (900.0 * std::pow (9.0, tone), fs);
                break;
            case kPedalFuzz:
            {
                fzGain = 12.0 * std::pow (25.0, drive);
                lpF.set (1100.0, fs);
                dcF.set (28.0, fs);
                const double tilt = (tone - 0.5) * 16.0; // dB, highs up when positive
                tiltLo = dsp::dbToGain (-0.5 * tilt);
                tiltHi = dsp::dbToGain (0.5 * tilt);
                envC = std::exp (-1.0 / (0.030 * fs));
                break;
            }
            default: break;
        }
    }

    double process (double x) noexcept
    {
        switch (type)
        {
            case kPedalBoost:
            {
                const double y = boostGain * hpB.hp (x);
                const double q = y / std::sqrt (std::sqrt (1.0 + std::pow (y * (1.0 / 6.0), 4.0)));
                return q * level;
            }
            case kPedalOverdrive:
            {
                const double low = lpO.lp (x);
                const double high = x - low;
                const double clipped = std::tanh (odGain * high) * 0.30;
                return lpT.lp (low + clipped) * level;
            }
            case kPedalFuzz:
            {
                const double u = fzGain * x;
                const double a = std::min (std::abs (u), 6.0);
                envF = a + envC * (envF - a);
                const double z = u + 0.12 - 0.55 * std::tanh (0.45 * envF);
                double y;
                if (z >= 0.0)
                    y = 0.55 * hardish (z / 0.55);
                else
                    y = 0.95 * hardish (z / 0.95);
                const double low = lpF.lp (y);
                const double t = low * tiltLo + (y - low) * tiltHi;
                return dcF.hp (t) * 0.55 * level;
            }
            default: return x;
        }
    }

private:
    static double hardish (double v) noexcept
    {
        const double v2 = v * v;
        return v / std::sqrt (std::sqrt (1.0 + v2 * v2));
    }

    double fs = 44100.0, level = 1.0, boostGain = 1.0, odGain = 3.0, fzGain = 12.0, tiltLo = 1.0, tiltHi = 1.0;
    double envF = 0.0, envC = 0.99;
    int type = kPedalOff;
    Lp1 hpB, lpO, lpT, lpF, dcF;
};

// ================================================================================================ tone stack
/** Passive tone network, solved sample by sample (trapezoidal rule, nodal analysis), so the three controls interact
    like the real network and the numerics stay good at any sample rate.

    Network (generic, our own choice; values per channel in AmpVoicing.h):
      Vin --C1-- A,   Vin --Rs-- J,   A --Rt-- J (treble pot, wiper = output),   J --Rb'-- ground (bass),
      J --C2-- ground,   J --C3-- M,   M --Rm'-- ground (mid).
    Output (unloaded wiper) = t * V(A) + (1 - t) * V(J). Rb' = Rb * bass (bass at 0 shunts the lows), Rm' = Rm * mid.
    Third order (three capacitors). */
class ToneStack
{
public:
    void prepare (double osRate, const StackValues& v) noexcept
    {
        fs = osRate;
        sv = v;
        g1 = 2.0 * sv.c1 * fs;
        g2 = 2.0 * sv.c2 * fs;
        g3 = 2.0 * sv.c3 * fs;
        reset();
        pots[0] = pots[1] = pots[2] = -1.0;
        setPots (0.5, 0.5, 0.5);
    }
    void reset() noexcept { h1 = h2 = h3 = 0.0; vA = vJ = vM = 0.0; }

    /** treble, mid, bass in 0..1. */
    void setPots (double treble, double mid, double bassPot) noexcept
    {
        if (treble == pots[0] && mid == pots[1] && bassPot == pots[2])
            return;
        pots[0] = treble;
        pots[1] = mid;
        pots[2] = bassPot;
        t = std::clamp (treble, 0.0, 1.0);
        const double rb = sv.rb * std::max (bassPot, 0.003);
        const double rm = std::max (sv.rm * mid, 1.0);
        const double iRt = 1.0 / sv.rt, iRs = 1.0 / sv.rs;
        const double a11 = g1 + iRt, a12 = -iRt;
        const double a22 = iRt + iRs + 1.0 / rb + g2 + g3, a23 = -g3;
        const double a33 = g3 + 1.0 / rm;
        iRsVal = iRs;
        // inverse of the symmetric tridiagonal matrix [[a11 a12 0] [a12 a22 a23] [0 a23 a33]]
        const double det = a11 * (a22 * a33 - a23 * a23) - a12 * a12 * a33;
        const double id = 1.0 / det;
        inv[0] = (a22 * a33 - a23 * a23) * id;
        inv[1] = -a12 * a33 * id;
        inv[2] = a12 * a23 * id;
        inv[3] = (a11 * a33) * id;
        inv[4] = -a11 * a23 * id;
        inv[5] = (a11 * a22 - a12 * a12) * id;
    }

    double process (double vin) noexcept
    {
        const double r0 = g1 * vin - h1;
        const double r1 = vin * iRsVal + h2 + h3;
        const double r2 = -h3;
        const double a = inv[0] * r0 + inv[1] * r1 + inv[2] * r2;
        const double j = inv[1] * r0 + inv[3] * r1 + inv[4] * r2;
        const double m = inv[2] * r0 + inv[4] * r1 + inv[5] * r2;
        h1 = 2.0 * g1 * (vin - a) - h1;
        h2 = 2.0 * g2 * j - h2;
        h3 = 2.0 * g3 * (j - m) - h3;
        vA = a;
        vJ = j;
        vM = m;
        return t * a + (1.0 - t) * j;
    }

private:
    double fs = 44100.0, g1 = 0.0, g2 = 0.0, g3 = 0.0, h1 = 0.0, h2 = 0.0, h3 = 0.0, t = 0.5, iRsVal = 0.0;
    double vA = 0.0, vJ = 0.0, vM = 0.0, inv[6] = {}, pots[3] = { -1.0, -1.0, -1.0 };
    StackValues sv {};
};

// ================================================================================================ head
/** Values (already smoothed) that drive the head on the grid. gain, bass, mid, treble, master 0..10; sag 0..1. */
struct HeadControls
{
    double gain = 5.0, bass = 5.0, mid = 5.0, treble = 5.0, master = 5.0, sag = 0.3;
    bool bright = false;
};

/** log (cosh (a)), the antiderivative of tanh, without overflow. */
inline double logCosh (double a) noexcept
{
    a = std::abs (a);
    return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
}

/** First-order antiderivative anti-aliasing of tanh: the input is treated as piecewise linear between samples. */
struct AdaaTanh
{
    double prev = 0.0, prevF = 0.0;
    void reset() noexcept { prev = prevF = 0.0; }
    double process (double x) noexcept
    {
        const double f = logCosh (x);
        const double d = x - prev;
        const double y = std::abs (d) > 1.0e-5 ? (f - prevF) / d : std::tanh (0.5 * (x + prev));
        prev = x;
        prevF = f;
        return y;
    }
};

/** Tube-like stage: asymmetric tanh curves (C1 at zero), grid conduction shifts the bias through a slow RC (20 ms).
    The curve is evaluated with first-order antiderivative anti-aliasing. */
struct TubeStage
{
    double lim[2] = { 1.0, 1.2 };
    double depth = 0.3, thr = 0.8, bias = 0.0, rc = 0.999;
    double prev = 0.0, prevF = 0.0;
    void prepare (double osRate) noexcept { rc = std::exp (-1.0 / (0.020 * osRate)); }
    void reset() noexcept { bias = prev = prevF = 0.0; }
    double process (double u) noexcept
    {
        const double over = u > thr ? u - thr : 0.0;
        bias = depth * over + rc * (bias - depth * over);
        const double v = u - bias;
        const double l = v >= 0.0 ? lim[0] : lim[1];
        const double f = l * l * logCosh (v / l);
        const double d = v - prev;
        double y;
        if (std::abs (d) > 1.0e-5)
            y = (f - prevF) / d;
        else
        {
            const double m = 0.5 * (v + prev);
            const double lm = m >= 0.0 ? lim[0] : lim[1];
            y = lm * std::tanh (m / lm);
        }
        prev = v;
        prevF = f;
        return y;
    }
};

/** Pre-amp channel (two stages, three for Lead), tone stack, master, push-pull power stage with supply sag.
    Runs at the oversampled rate. The output of process() is in the range of +-1 (the head level). */
class Head
{
public:
    void prepare (double osRate) noexcept
    {
        fs = osRate;
        setChannel (channel);
    }
    void setChannel (int ch) noexcept
    {
        channel = std::clamp (ch, 0, (int) kNumChannels - 1);
        const ChannelVoicing& v = kVoicing[channel];
        lpBright.set (1800.0, fs);
        lpCouple.set (v.couplingHz, fs);
        s1.prepare (fs);
        s1.lim[0] = v.s1Pos;
        s1.lim[1] = v.s1Neg;
        s1.depth = v.biasDepth;
        s1.thr = v.biasThreshold;
        s2.prepare (fs);
        s2.lim[0] = v.s2Pos;
        s2.lim[1] = v.s2Neg;
        s2.depth = v.biasDepth * 0.6;
        s2.thr = v.biasThreshold + 0.1;
        s3.prepare (fs);
        s3.lim[0] = v.s3Pos;
        s3.lim[1] = v.s3Neg;
        s3.depth = v.biasDepth * 0.6;
        s3.thr = v.biasThreshold + 0.1;
        lpInter.set (v.interLpHz, fs);
        lpInter2.set (v.interLpHz, fs);
        hpInter.set (v.interHpHz, fs);
        hp3.set (v.s3HpHz, fs);
        lp3.set (v.s3LpHz, fs);
        lp3b.set (v.s3LpHz, fs);
        g2 = dsp::dbToGain (v.s2DriveDb);
        g3 = dsp::dbToGain (v.s3DriveDb);
        makeup = dsp::dbToGain (v.stackMakeupDb);
        stack.prepare (fs, v.stack);
        envC[0] = std::exp (-1.0 / (0.008 * fs));
        envC[1] = std::exp (-1.0 / (0.120 * fs));
        reset();
        tick (ctl);
    }
    void reset() noexcept
    {
        lpBright.reset();
        lpCouple.reset();
        lpInter.reset();
        lpInter2.reset();
        hpInter.reset();
        hp3.reset();
        lp3.reset();
        lp3b.reset();
        s1.reset();
        s2.reset();
        s3.reset();
        stack.reset();
        supply = 0.0;
        lastOut = 0.0;
        adaaPower.reset();
    }
    int getChannel() const noexcept { return channel; }

    /** Grid rate. */
    void tick (const HeadControls& c) noexcept
    {
        ctl = c;
        const ChannelVoicing& v = kVoicing[channel];
        g1 = dsp::dbToGain (v.s1BaseDb + (c.gain - 5.0) * v.s1SlopeDb);
        gm = dsp::dbToGain (v.masterBaseDb + (c.master - 5.0) * v.masterSlopeDb);
        brightK = c.bright ? dsp::dbToGain (v.brightDb * (1.0 - c.gain * 0.1)) - 1.0 : 0.0;
        stack.setPots (c.treble * 0.1, c.mid * 0.1, c.bass * 0.1);
        sagHead = 1.0 - v.sagHeadroom * c.sag;
        sagGain = v.sagGain * c.sag;
        crossover = v.crossover;
    }

    /** Supply load of the power stage, 0..1 (follows |output|: attack 8 ms, release 120 ms). */
    double getSupplyLoad() const noexcept { return supply; }

    double process (double x) noexcept
    {
        const ChannelVoicing& v = kVoicing[channel];
        double b = x;
        if (brightK != 0.0)
            b += brightK * (x - lpBright.lp (x));
        b = lpCouple.hp (b);
        double s = s1.process (g1 * b);
        s = lpInter2.lp (lpInter.lp (s));
        s = hpInter.hp (s);
        s = s2.process (g2 * s);
        if (v.hasStage3)
        {
            s = hp3.hp (s);
            s = s3.process (g3 * s);
            s = lp3b.lp (lp3.lp (s));
        }
        const double ts = stack.process (s) * makeup;
        // push-pull power stage with supply sag: the supply load lowers headroom and gain
        const double headroom = 1.0 - (1.0 - sagHead) * supply;
        const double gainLoss = 1.0 - sagGain * supply;
        const double z = gm * ts * gainLoss / headroom;
        const double soft = 1.0 - crossover * std::exp (-(z * z) * (1.0 / (0.08 * 0.08)));
        const double y = headroom * adaaPower.process (z * soft);
        const double ay = std::abs (y);
        supply = ay + envC[ay > supply ? 0 : 1] * (supply - ay);
        lastOut = y;
        return y;
    }

private:
    double fs = 44100.0;
    int channel = kCrunch;
    HeadControls ctl;
    Lp1 lpBright, lpCouple, lpInter, lpInter2, hpInter, hp3, lp3, lp3b;
    TubeStage s1, s2, s3;
    AdaaTanh adaaPower;
    ToneStack stack;
    double g1 = 1.0, g2 = 1.0, g3 = 1.0, gm = 1.0, makeup = 1.0, brightK = 0.0, sagHead = 1.0, sagGain = 0.0, crossover = 0.0;
    double envC[2] = { 0.99, 0.999 }, supply = 0.0, lastOut = 0.0;
};

// ================================================================================================ after the power stage
/** Base rate: presence (post shelf that shrinks as the power stage saturates), output transformer band limits, trim. */
class PowerOutput
{
public:
    void prepare (double sampleRate, int channel) noexcept
    {
        fs = sampleRate;
        const ChannelVoicing& v = kVoicing[std::clamp (channel, 0, (int) kNumChannels - 1)];
        presHp.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, v.presenceHz, 0.6));
        xHp.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, v.xfmrHpHz, 0.7071067811865476));
        xLp.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, std::min (v.xfmrLpHz, 0.45 * fs), v.xfmrQ));
        presGain = v.presenceGain;
        trim = dsp::dbToGain (v.trimDb);
        reset();
    }
    void reset() noexcept
    {
        presHp.reset();
        xHp.reset();
        xLp.reset();
    }
    /** presence01 0..1, supply load 0..1. */
    double process (double y, double presence01, double load) noexcept
    {
        const double k = presGain * presence01 * (1.0 - 0.75 * std::clamp (load, 0.0, 1.0));
        const double p = y + k * presHp.process (y);
        return xLp.process (xHp.process (p)) * trim;
    }

private:
    double fs = 44100.0, presGain = 0.5, trim = 1.0;
    dsp::Biquad presHp, xHp, xLp;
};
} // namespace ofx::amp
