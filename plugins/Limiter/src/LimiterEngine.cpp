#include "LimiterEngine.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::limiter
{
using namespace ofx::dsp;

namespace
{
    constexpr double kRampMs = 20.0;
    constexpr double kMaxWarmReduction = 0.8913; // -1 dB: the soft clipper never takes more than this

    int msToSamples (double ms, double fs) noexcept
    {
        return (int) std::lround (ms * 0.001 * fs);
    }

    double warmClip (double x, double ceilingLin) noexcept
    {
        const double u = std::abs (x) / ceilingLin;
        if (u <= 0.7)
            return x;
        const double v = 0.7 + 0.3 * std::tanh ((u - 0.7) / 0.3);
        return x * std::max (v / u, kMaxWarmReduction);
    }
} // namespace

int Engine::limiterDelay (double fs, bool punchy, bool truePeak) noexcept
{
    return msToSamples (kSingleLookaheadMs, fs) + (punchy ? msToSamples (kPunchyExtraMs, fs) : 0)
           + (truePeak ? LookaheadLimiter::kTruePeakDelay : 0);
}

int Engine::latencySamples (int mode, int character, bool truePeak, double sampleRate) noexcept
{
    const bool punchy = character == kPunchy;
    if (mode == kMultiband)
        return limiterDelay (sampleRate, punchy, false) + limiterDelay (sampleRate, punchy, truePeak);
    return limiterDelay (sampleRate, punchy, truePeak);
}

double Engine::inputGainDb (const Params& p) noexcept
{
    return p.linkFaders ? (double) p.ceiling - (double) p.threshold : -(double) p.threshold;
}

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    const int maxLook = msToSamples (kSingleLookaheadMs + kPunchyExtraMs, fs) + 4;
    mainLimiter.prepare (fs, maxLook);
    for (auto& l : bandLimiter)
        l.prepare (fs, maxLook);
    for (auto& c : crossover)
        c.prepare (fs, 4);
    inSm.prepare (fs, kRampMs);
    compSm.prepare (fs, kRampMs);
    for (auto& s : bandGainSm)
        s.prepare (fs, kRampMs);
    xoverApplied = { 0.0, 0.0, 0.0, 0.0 };
    bandsApplied = 0;
    modeApplied = -1;
    bitsApplied = shapeApplied = -1;
    initialised = false;
    reset();
}

void Engine::reset() noexcept
{
    mainLimiter.reset();
    for (auto& l : bandLimiter)
        l.reset();
    for (auto& c : crossover)
        c.reset();
    dither.reset();
    for (auto& d : outTruePeak)
        d.reset();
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

    const double gainDb = inputGainDb (p);
    setT (inSm, dbToGain (gainDb));
    setT (compSm, p.autoGain ? dbToGain (-gainDb) : 1.0);
    for (int b = 0; b < 5; ++b)
        setT (bandGainSm[(size_t) b], dbToGain (p.bandGain[b]));

    if (p.mode != modeApplied)
    {
        if (modeApplied >= 0)
            reset();
        modeApplied = p.mode;
    }

    // ---- limiters
    const bool punchy = p.character == kPunchy;
    LookaheadLimiter::Config c;
    c.look = msToSamples (kSingleLookaheadMs, fs) + (punchy ? msToSamples (kPunchyExtraMs, fs) : 0);
    c.ceilingDb = p.ceiling;
    c.kneeDb = p.softKnee;
    c.releaseMs = p.release;
    c.autoMode = p.autoRelease;
    c.punchy = punchy;
    c.truePeak = p.truePeak;
    mainLimiter.configure (c);

    const int nb = std::clamp (p.bandsN, 3, 5);
    for (int b = 0; b < 5; ++b)
    {
        auto bc = c;
        bc.truePeak = false;
        bc.releaseMs = p.release * std::clamp ((double) p.bandRelease[b], 0.25, 4.0);
        bc.priority = std::clamp ((double) p.bandPriority[b], 0.0, 100.0) * 0.01;
        bandLimiter[(size_t) b].configure (bc);
    }

    // ---- crossover: ascending, at least 1/3 octave apart
    if (nb != bandsApplied)
    {
        bandsApplied = nb;
        for (auto& x : crossover)
            x.prepare (fs, nb);
        xoverApplied = { 0.0, 0.0, 0.0, 0.0 };
    }
    double prev = 0.0;
    for (int i = 0; i < nb - 1; ++i)
    {
        double f = std::clamp ((double) p.xover[i], 20.0, 20000.0);
        if (i > 0)
            f = std::max (f, prev * 1.2599);
        f = std::min (f, 0.45 * fs / std::pow (1.2599, (nb - 2) - i));
        prev = f;
        if (std::abs (f - xoverApplied[(size_t) i]) > 1.0e-4 * f)
        {
            xoverApplied[(size_t) i] = f;
            for (auto& x : crossover)
                x.setFrequency (i, f);
        }
    }

    // ---- dither
    if (p.ditherBits != bitsApplied || p.ditherShape != shapeApplied)
    {
        bitsApplied = p.ditherBits;
        shapeApplied = p.ditherShape;
        const int bits = p.ditherBits == kDither24 ? 24 : p.ditherBits == kDither20 ? 20 : 16;
        const auto shape = p.ditherShape == kShaped1 ? Dither::Shaping::Mild
                           : p.ditherShape == kShaped2 ? Dither::Shaping::Strong
                                                       : Dither::Shaping::None;
        dither.prepare (bits, shape, 2);
    }
    initialised = true;
}

bool Engine::process (const Params& p, float* left, float* right, int n, BlockMeters& meters) noexcept
{
    applyParams (p);

    const bool multi = p.mode == kMultiband;
    const int nb = std::clamp (p.bandsN, 3, 5);
    const double ceilingLin = dbToGain (p.ceiling);
    const double enhance = std::clamp ((double) p.enhance, 0.0, 100.0) * 0.01;
    const bool warm = p.character == kWarm;
    const bool dithering = p.ditherBits != kDitherOff;
    bool anySolo = false;
    for (int b = 0; b < nb; ++b)
        anySolo = anySolo || p.bandSolo[b];

    double nanProbe = 0.0;
    double inPeak[2] { 0.0, 0.0 }, outPeak[2] { 0.0, 0.0 }, tpPeak = 0.0;
    double maxReduction = 0.0, bandReduction[5] { 0.0, 0.0, 0.0, 0.0, 0.0 };

    for (int i = 0; i < n; ++i)
    {
        const double gIn = inSm.next();
        const double gComp = compSm.next();

        double x[2] { (double) left[i], (double) right[i] };
        inPeak[0] = std::max (inPeak[0], std::abs (x[0]));
        inPeak[1] = std::max (inPeak[1], std::abs (x[1]));
        if (p.mono)
            x[0] = x[1] = 0.5 * (x[0] + x[1]);

        for (auto& v : x)
        {
            v *= gIn;
            if (enhance > 0.0)
                v += enhance * (std::tanh (v) - v);
            if (warm)
                v = warmClip (v, ceilingLin);
        }

        double l, r;
        if (! multi)
        {
            l = x[0];
            r = x[1];
            mainLimiter.process (l, r);
        }
        else
        {
            double sig[2][5] {};
            crossover[0].process (x[0], sig[0]);
            crossover[1].process (x[1], sig[1]);
            l = r = 0.0;
            for (int b = 0; b < 5; ++b)
            {
                const double bg = bandGainSm[(size_t) b].next();
                if (b >= nb)
                    continue;
                double bl = sig[0][b] * bg, br = sig[1][b] * bg;
                if (anySolo && ! p.bandSolo[b])
                    bl = br = 0.0;
                bandLimiter[(size_t) b].process (bl, br);
                bandReduction[b] = std::max (bandReduction[b], -bandLimiter[(size_t) b].getGainDb());
                l += bl;
                r += br;
            }
            mainLimiter.process (l, r);
        }

        maxReduction = std::max (maxReduction, -mainLimiter.getGainDb());
        l *= gComp;
        r *= gComp;
        nanProbe += (l - l) + (r - r);

        float ol = (float) std::clamp (l, -kOutputLimit, kOutputLimit);
        float orr = (float) std::clamp (r, -kOutputLimit, kOutputLimit);
        if (dithering)
        {
            ol = dither.process (ol, 0);
            orr = p.mono ? ol : dither.process (orr, 1); // mono: one dithered signal on both outputs
        }
        outPeak[0] = std::max (outPeak[0], (double) std::abs (ol));
        outPeak[1] = std::max (outPeak[1], (double) std::abs (orr));
        tpPeak = std::max ({ tpPeak, outTruePeak[0].process (ol), outTruePeak[1].process (orr) });
        left[i] = ol;
        right[i] = orr;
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
    meters.truePeak = std::max (meters.truePeak, tpPeak);
    meters.reductionDb = std::max (meters.reductionDb, maxReduction);
    for (int b = 0; b < 5; ++b)
        meters.bandReductionDb[b] = std::max (meters.bandReductionDb[b], bandReduction[b]);
    return true;
}
} // namespace ofx::limiter
