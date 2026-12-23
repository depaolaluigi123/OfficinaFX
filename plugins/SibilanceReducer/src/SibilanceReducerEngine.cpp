#include "SibilanceReducerEngine.h"

#include <ofx/dsp/Ballistics.h>
#include <ofx/dsp/GainComputer.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::sibilancereducer
{
using namespace ofx::dsp;

namespace
{
    constexpr double kButterworthQ = 0.70710678118654752;
    constexpr double kKneeDb = 4.0;
    constexpr double kRampMs = 20.0;
    constexpr double kBandDecaySeconds = 0.005;
    constexpr double kWideDecaySeconds = 0.020;
    constexpr double kQuietFloorDb = -70.0; // auto threshold: below this broadband level nothing is reduced
} // namespace

int Engine::lookaheadSamples (float lookaheadMs, double sampleRate) noexcept
{
    const double ms = std::clamp ((double) lookaheadMs, 0.0, kMaxLookaheadMs);
    return (int) std::lround (ms * 0.001 * sampleRate);
}

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& f : detHp)
        f.prepare (fs);
    for (auto& f : detLp)
        f.prepare (fs);
    for (auto& f : suppFilter)
        f.prepare (fs);
    for (auto& d : bandDetector)
        d.prepare (fs, 0.010, kBandDecaySeconds);
    for (auto& d : wideDetector)
        d.prepare (fs, 0.010, kWideDecaySeconds);
    const int maxDelay = (int) std::ceil (kMaxLookaheadMs * 0.001 * fs) + 2;
    for (auto& d : delay)
        d.prepare (maxDelay);
    mixSm.prepare (fs, kRampMs);
    outSm.prepare (fs, kRampMs);
    detLowApplied = detHighApplied = suppFcApplied = suppQApplied = 0.0;
    shapeApplied = -1;
    initialised = false;
    reset();
}

void Engine::reset() noexcept
{
    for (auto& f : detHp)
        f.reset();
    for (auto& f : detLp)
        f.reset();
    for (auto& f : suppFilter)
        f.reset();
    for (auto& d : bandDetector)
        d.reset();
    for (auto& d : wideDetector)
        d.reset();
    for (auto& d : delay)
        d.reset();
    gainDb = 0.0;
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
    setT (mixSm, std::clamp ((double) p.mix, 0.0, 100.0) * 0.01);
    setT (outSm, dbToGain (p.outGain));

    attackCoeff = timeToCoefficient (p.attack, fs);
    releaseCoeff = timeToCoefficient (p.release, fs);

    const double nyq = 0.45 * fs;
    auto band = [nyq] (double lo, double hi, double& outLo, double& outHi)
    {
        outLo = std::clamp (std::min (lo, hi), 20.0, nyq / 1.1);
        outHi = std::clamp (std::max (hi, outLo * 1.1), outLo * 1.1, nyq);
    };

    double dLo, dHi, sLo, sHi;
    band (p.detLow, p.detHigh, dLo, dHi);
    if (p.linkBands)
    {
        sLo = dLo;
        sHi = dHi;
    }
    else
        band (p.suppLow, p.suppHigh, sLo, sHi);

    if (dLo != detLowApplied || dHi != detHighApplied)
    {
        detLowApplied = dLo;
        detHighApplied = dHi;
        for (auto& f : detHp)
            f.set (SvfFilter::Mode::HighPass, dLo, kButterworthQ);
        for (auto& f : detLp)
            f.set (SvfFilter::Mode::LowPass, dHi, kButterworthQ);
    }

    double fc, q;
    if (p.filterShape == kHighShelf)
    {
        fc = sLo;
        q = kButterworthQ;
    }
    else
    {
        fc = std::sqrt (sLo * sHi);
        q = std::clamp (fc / (sHi - sLo), 0.3, 10.0);
    }
    if (fc != suppFcApplied || q != suppQApplied || p.filterShape != shapeApplied)
    {
        suppFcApplied = fc;
        suppQApplied = q;
        shapeApplied = p.filterShape;
        for (auto& f : suppFilter)
            f.set (p.filterShape == kHighShelf ? SvfFilter::Mode::HighPass : SvfFilter::Mode::BandPass, fc, q);
    }

    const int la = lookaheadSamples (p.lookahead, fs);
    for (auto& d : delay)
        d.setDelay (la);
    initialised = true;
}

bool Engine::process (const Params& p, float* left, float* right, int n, BlockMeters& meters) noexcept
{
    applyParams (p);

    double nanProbe = 0.0;
    double inPeak[2] { 0.0, 0.0 }, outPeak[2] { 0.0, 0.0 };
    double maxReduction = 0.0, maxDetector = -200.0;
    const bool split = p.mode == kSplit;

    for (int i = 0; i < n; ++i)
    {
        const double mixV = mixSm.next();
        const double outV = outSm.next();

        double x[2] { (double) left[i], (double) right[i] };
        inPeak[0] = std::max (inPeak[0], std::abs (x[0]));
        inPeak[1] = std::max (inPeak[1], std::abs (x[1]));
        if (p.mono)
            x[0] = x[1] = 0.5 * (x[0] + x[1]);

        // ---- detection (linked: the louder channel drives both)
        double det[2], bandDb[2], wideDb[2];
        for (int c = 0; c < 2; ++c)
        {
            det[c] = detLp[(size_t) c].process (detHp[(size_t) c].process (x[c]));
            bandDb[c] = bandDetector[(size_t) c].process (det[c]);
            wideDb[c] = wideDetector[(size_t) c].process (x[c]);
        }
        const double band = std::max (bandDb[0], bandDb[1]);
        const double wide = std::max (wideDb[0], wideDb[1]);
        double level = band;
        if (p.autoThreshold)
            level = wide < kQuietFloorDb ? -200.0 : band - wide;

        double target = compressorGainDb (level, p.threshold, p.ratio, kKneeDb);
        target = std::max (target, std::min (0.0, (double) p.range));
        gainDb = smoothGainDb (gainDb, target, attackCoeff, releaseCoeff);
        const double g = gainDb == 0.0 ? 1.0 : dbToGain (gainDb);

        maxReduction = std::max (maxReduction, -gainDb);
        maxDetector = std::max (maxDetector, level);

        // ---- audio path
        double y[2];
        for (int c = 0; c < 2; ++c)
        {
            const double xd = delay[(size_t) c].process (x[c]);
            double wet;
            if (split)
                wet = xd - (1.0 - g) * suppFilter[(size_t) c].process (xd);
            else
                wet = xd * g;

            double v = (wet * mixV + xd * (1.0 - mixV)) * outV;
            if (p.listen == kListenDetector)
                v = det[c];
            else if (p.listen == kListenRemoved)
                v = xd - wet;
            nanProbe += v - v;
            y[c] = std::clamp (v, -kOutputLimit, kOutputLimit);
            outPeak[c] = std::max (outPeak[c], std::abs (y[c]));
        }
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
    meters.reductionDb = std::max (meters.reductionDb, maxReduction);
    meters.detectorDb = std::max (meters.detectorDb, maxDetector);
    return true;
}
} // namespace ofx::sibilancereducer
