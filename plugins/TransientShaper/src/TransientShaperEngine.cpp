#include "TransientShaperEngine.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::transientshaper
{
using namespace ofx::dsp;

namespace
{
    constexpr double kPeakReleaseMs = 25.0;
    constexpr double kFastAttackMs = 0.2;
    constexpr double kAttackScale = 0.75; // dB of gain per dB of detected attack / decay at 100 %
    constexpr double kSustainScale = 0.75;
    constexpr double kMaxGainDb = 24.0;
    constexpr double kAmountRampMs = 20.0;
    constexpr double kDbToNeper = 0.11512925464970229; // ln(10) / 20

    double shapeSmoothMs (int shape) noexcept
    {
        switch (shape)
        {
            case kSharp: return 0.15;
            case kSoft: return 2.5;
            default: return 0.6;
        }
    }
} // namespace

// ------------------------------------------------------------------------------------------- Analyzer
void Analyzer::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    releaseCoeff = timeToCoefficient (kPeakReleaseMs, fs);
    fastCoeff = timeToCoefficient (kFastAttackMs, fs);
    setDurations (10.0, 300.0);
    setHoldMs (15.0);
    reset();
}

void Analyzer::reset() noexcept
{
    holdLeft = 0;
    p = f = s = s2 = 0.0;
}

void Analyzer::setHoldMs (double ms) noexcept
{
    holdSamples = std::max (1, (int) std::lround (ms * 0.001 * fs));
}

void Analyzer::setDurations (double attackDurationMs, double sustainDurationMs) noexcept
{
    slowCoeff = timeToCoefficient (attackDurationMs, fs);
    s2Coeff = timeToCoefficient (sustainDurationMs, fs);
}

Analyzer::Result Analyzer::process (double peakIn) noexcept
{
    if (peakIn >= p)
    {
        p = peakIn;
        holdLeft = holdSamples;
    }
    else if (holdLeft > 0)
        --holdLeft;
    else
        p *= releaseCoeff;
    if (p < 1.0e-12)
        p = 0.0;

    f = p > f ? p + fastCoeff * (f - p) : p;
    s = p > s ? p + slowCoeff * (s - p) : p;
    s2 = std::max (p, s2 * s2Coeff);
    if (s2 < 1.0e-12)
        s2 = 0.0;

    constexpr double eps = 1.0e-5; // -100 dBFS: keeps the ratios finite in silence
    Result r;
    r.gapA = std::clamp (20.0 * std::log10 ((f + eps) / (s + eps)), 0.0, 30.0);
    r.gapS = std::clamp (20.0 * std::log10 ((s2 + eps) / (f + eps)), 0.0, 40.0);
    r.weight = std::clamp ((20.0 * std::log10 (p + 1.0e-9) + 90.0) / 15.0, 0.0, 1.0);
    return r;
}

// ------------------------------------------------------------------------------------------- Engine
void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& b : bands)
        b.analyzer.prepare (fs);
    for (auto& s : attackAmt)
        s.prepare (fs, kAmountRampMs);
    for (auto& s : sustainAmt)
        s.prepare (fs, kAmountRampMs);
    mixSm.prepare (fs, kAmountRampMs);
    outSm.prepare (fs, kAmountRampMs);
    for (auto& c : crossover)
        c.prepare (fs, kBands);
    limiterRelease = timeToCoefficient (80.0, fs);
    initialised = false;
    reset();
}

void Engine::reset() noexcept
{
    for (auto& b : bands)
    {
        b.analyzer.reset();
        b.gainA = b.gainS = 0.0;
    }
    for (auto& c : crossover)
        c.reset();
    limiterGain = 1.0;
}

double Engine::shapeCurve (int shape, double x) noexcept
{
    switch (shape)
    {
        case kSharp: return x;
        case kSoft: return 15.0 * std::tanh (x / 15.0);
        default: return x / (1.0 + x / 30.0);
    }
}

void Engine::applyParams (const Params& p) noexcept
{
    cur = p;
    auto setT = [this] (SmoothedParam& s, double v)
    {
        if (initialised)
            s.setTarget (v);
        else
            s.setCurrent (v);
    };

    const bool multi = p.mode == kMultiband;
    for (int b = 0; b < kBands; ++b)
    {
        const double a = multi ? std::clamp ((double) p.attack + (double) p.bandAttack[b], -100.0, 100.0) : (double) p.attack;
        const double s = multi ? std::clamp ((double) p.sustain + (double) p.bandSustain[b], -100.0, 100.0) : (double) p.sustain;
        setT (attackAmt[(size_t) b], a * 0.01);
        setT (sustainAmt[(size_t) b], s * 0.01);
    }
    setT (mixSm, std::clamp ((double) p.mix, 0.0, 100.0) * 0.01);
    setT (outSm, dbToGain (p.outGain));

    attackSmooth = timeToCoefficient (shapeSmoothMs (p.attackShape), fs);
    sustainSmooth = timeToCoefficient (shapeSmoothMs (p.sustainShape), fs);
    attackDz = (1.0 - std::clamp ((double) p.attackSens, 0.0, 100.0) * 0.01) * 6.0;
    sustainDz = (1.0 - std::clamp ((double) p.sustainSens, 0.0, 100.0) * 0.01) * 6.0;

    // crossover frequencies: ascending, at least 1/3 octave apart
    double prev = 0.0;
    for (int i = 0; i < 3; ++i)
    {
        double f = std::clamp ((double) p.xover[i], 20.0, 20000.0);
        if (i > 0)
            f = std::max (f, prev * 1.2599);
        f = std::min (f, 0.45 * fs / std::pow (1.2599, 2 - i));
        prev = f;
        if (std::abs (f - xoverApplied[(size_t) i]) > 1.0e-4 * f)
        {
            xoverApplied[(size_t) i] = f;
            for (auto& c : crossover)
                c.setFrequency (i, f);
        }
    }

    for (int b = 0; b < kBands; ++b)
    {
        auto& a = bands[(size_t) b].analyzer;
        a.setDurations (p.attackDuration, p.sustainDuration);
        if (! multi)
            a.setHoldMs (15.0);
        else
        {
            const double lo = b == 0 ? 20.0 : xoverApplied[(size_t) b - 1];
            a.setHoldMs (std::clamp (1200.0 / lo, 4.0, 25.0));
        }
    }
    initialised = true;
}

void Engine::gains (BandState& b, double peak, double attackAmount, double sustainAmount, double& linA,
                    double& linS) noexcept
{
    const auto r = b.analyzer.process (peak);

    const double xa = std::max (0.0, r.gapA - attackDz) * r.weight;
    const double xs = std::max (0.0, r.gapS - sustainDz) * r.weight;
    const double targetA = std::clamp (attackAmount * kAttackScale * shapeCurve (cur.attackShape, xa), -kMaxGainDb, kMaxGainDb);
    const double targetS = std::clamp (sustainAmount * kSustainScale * shapeCurve (cur.sustainShape, xs), -kMaxGainDb, kMaxGainDb);

    b.gainA = flushTiny (attackSmooth * b.gainA + (1.0 - attackSmooth) * targetA);
    b.gainS = flushTiny (sustainSmooth * b.gainS + (1.0 - sustainSmooth) * targetS);
    linA = b.gainA == 0.0 ? 1.0 : std::exp (b.gainA * kDbToNeper);
    linS = b.gainS == 0.0 ? 1.0 : std::exp (b.gainS * kDbToNeper);
}

bool Engine::process (const Params& p, float* left, float* right, int n, BlockMeters& meters) noexcept
{
    applyParams (p);

    const bool multi = p.mode == kMultiband;
    const int nb = multi ? kBands : 1;
    double nanProbe = 0.0;
    double inPeak[2] { 0.0, 0.0 }, outPeak[2] { 0.0, 0.0 };
    double maxA = 0.0, maxS = 0.0;

    for (int i = 0; i < n; ++i)
    {
        const double mixV = mixSm.next();
        const double outV = outSm.next();
        double amtA[kBands], amtS[kBands];
        for (int b = 0; b < kBands; ++b)
        {
            amtA[b] = attackAmt[(size_t) b].next();
            amtS[b] = sustainAmt[(size_t) b].next();
        }

        double x[2] { (double) left[i], (double) right[i] };
        inPeak[0] = std::max (inPeak[0], std::abs (x[0]));
        inPeak[1] = std::max (inPeak[1], std::abs (x[1]));
        if (p.mono)
            x[0] = x[1] = 0.5 * (x[0] + x[1]);

        double sig[2][kBands] {};
        if (multi)
        {
            crossover[0].process (x[0], sig[0]);
            crossover[1].process (x[1], sig[1]);
        }
        else
        {
            sig[0][0] = x[0];
            sig[1][0] = x[1];
        }

        double wet[2] { 0.0, 0.0 }, listenA[2] { 0.0, 0.0 }, listenS[2] { 0.0, 0.0 };
        for (int b = 0; b < nb; ++b)
        {
            const double peak = std::max (std::abs (sig[0][b]), std::abs (sig[1][b]));
            double la = 1.0, ls = 1.0;
            gains (bands[(size_t) b], peak, amtA[b], amtS[b], la, ls);
            if (multi && ! p.bandOn[b])
                la = ls = 1.0;
            maxA = std::max (maxA, std::abs (bands[(size_t) b].gainA));
            maxS = std::max (maxS, std::abs (bands[(size_t) b].gainS));
            for (int c = 0; c < 2; ++c)
            {
                wet[c] += sig[c][b] * la * ls;
                listenA[c] += sig[c][b] * (la - 1.0);
                listenS[c] += sig[c][b] * (ls - 1.0);
            }
        }

        double y[2];
        for (int c = 0; c < 2; ++c)
        {
            double v = (wet[c] * mixV + x[c] * (1.0 - mixV)) * outV;
            if (p.listen == kListenAttack)
                v = listenA[c] * outV;
            else if (p.listen == kListenSustain)
                v = listenS[c] * outV;
            y[c] = v;
        }

        // output protection
        if (p.guard == kGuardClip)
        {
            for (auto& v : y)
            {
                const double a = std::abs (v);
                if (a > 0.9)
                    v = std::copysign (0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1), v);
            }
        }
        else if (p.guard == kGuardLimit)
        {
            const double need = std::max (std::abs (y[0]), std::abs (y[1]));
            const double target = need > 1.0 ? 1.0 / need : 1.0;
            limiterGain = std::min (target, 1.0 + limiterRelease * (limiterGain - 1.0));
            y[0] *= limiterGain;
            y[1] *= limiterGain;
        }

        for (int c = 0; c < 2; ++c)
        {
            nanProbe += y[c] - y[c];
            y[c] = std::clamp (y[c], -kOutputLimit, kOutputLimit);
            outPeak[c] = std::max (outPeak[c], std::abs (y[c]));
        }
        if (p.mono)
            y[1] = y[0];
        left[i] = (float) y[0];
        right[i] = (float) y[1];
    }

    if (! (nanProbe == 0.0))
    {
        reset();
        std::fill (left, left + n, 0.0f);
        std::fill (right, right + n, 0.0f);
        meters = BlockMeters {};
        return false;
    }

    for (int c = 0; c < 2; ++c)
    {
        meters.inPeak[c] = std::max (meters.inPeak[c], inPeak[c]);
        meters.outPeak[c] = std::max (meters.outPeak[c], outPeak[c]);
    }
    meters.attackGainDb = std::max (meters.attackGainDb, maxA);
    meters.sustainGainDb = std::max (meters.sustainGainDb, maxS);
    return true;
}
} // namespace ofx::transientshaper
