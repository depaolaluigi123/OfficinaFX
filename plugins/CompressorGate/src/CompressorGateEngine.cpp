#include "CompressorGateEngine.h"

#include <ofx/dsp/Ballistics.h>
#include <ofx/dsp/GainComputer.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::compressorgate
{
using namespace ofx::dsp;

namespace
{
    constexpr int kCoefficientInterval = 32; // samples between filter coefficient updates
    constexpr double kGainRampMs = 20.0;
    constexpr double kFilterRampMs = 30.0;
    constexpr double kRmsWindowSeconds = 0.010;
    constexpr double kPeakDecaySeconds = 0.020;
    constexpr double kAutoMakeupRefDb = -12.0;
    constexpr double kAutoReleaseFullSeconds = 1.0;

    BiquadType toBiquadType (int filterType) noexcept
    {
        switch (filterType)
        {
            case kLowPass: return BiquadType::LowPass;
            case kBandPass: return BiquadType::BandPass;
            case kNotch: return BiquadType::Notch;
            default: return BiquadType::HighPass;
        }
    }
}

int Engine::lookaheadSamples (double sampleRate) noexcept
{
    return static_cast<int> (std::lround (kLookaheadSeconds * sampleRate));
}

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& s : inGain)
        s.prepare (fs, kGainRampMs);
    for (auto* s : { &outGain, &mix, &makeup, &threshold, &ratio, &knee })
        s->prepare (fs, kGainRampMs);
    filterFreq.prepare (fs, kFilterRampMs);
    filterQ.prepare (fs, kFilterRampMs);

    for (auto& d : delay)
        d.prepare (lookaheadSamples (fs) + 1);
    for (auto& d : detector)
        d.prepare (fs, kRmsWindowSeconds, kPeakDecaySeconds);

    initialised = false;
    reset();
}

void Engine::reset() noexcept
{
    for (auto& f : scFilter)
        f.reset();
    for (auto& f : audioFilter)
        f.reset();
    for (auto& d : delay)
        d.reset();
    for (auto& d : detector)
        d.reset();
    for (auto& s : slots)
        s = Slot {};
    coefCounter = 0;
    filterDirty = true;
}

void Engine::updateFilterCoefficients() noexcept
{
    const auto c = makeBiquadCoeffs (toBiquadType (cur.filterType), fs, filterFreq.getCurrent(),
                                     filterQ.getCurrent());
    for (auto& f : scFilter)
        f.setCoeffs (c);
    for (auto& f : audioFilter)
        f.setCoeffs (c);
    filterDirty = false;
}

void Engine::applyParams (const Params& p) noexcept
{
    const bool typeChanged = initialised && p.filterType != cur.filterType;
    cur = p;

    auto setT = [this] (SmoothedParam& s, double v)
    {
        if (initialised)
            s.setTarget (v);
        else
            s.setCurrent (v);
    };

    setT (inGain[0], dbToGain (p.inGainL));
    setT (inGain[1], dbToGain (p.inGainR));
    setT (outGain, dbToGain (p.outGain));
    setT (mix, std::clamp (static_cast<double> (p.mix), 0.0, 100.0) * 0.01);
    setT (threshold, p.threshold);
    setT (ratio, p.ratio);
    setT (knee, p.knee);
    setT (filterFreq, p.filterFreq);
    setT (filterQ, p.filterQ);

    double mk = p.makeup;
    if (p.autoMakeup && p.compOn)
        mk -= 0.5 * compressorGainDb (kAutoMakeupRefDb, p.threshold, p.ratio, p.knee);
    setT (makeup, mk);

    attackCoeff = timeToCoefficient (p.attack, fs);
    gateGrowCoeff = timeToCoefficient (p.gateRelease, fs);  // closing
    gateShrinkCoeff = timeToCoefficient (p.gateAttack, fs); // opening
    holdSamples = static_cast<int> (std::lround (p.gateHold * 0.001 * fs));
    gateOpenDb = p.gateOpen;
    gateCloseDb = std::min (p.gateClose, p.gateOpen);

    const int delaySamples = p.lookahead ? lookaheadSamples (fs) : 0;
    for (auto& d : delay)
        d.setDelay (delaySamples);

    const auto mode = p.detector == kRms ? LevelDetector::Mode::Rms : LevelDetector::Mode::Peak;
    for (auto& d : detector)
        d.setMode (mode);

    if (! initialised || typeChanged)
        filterDirty = true;
    if (! initialised)
    {
        updateFilterCoefficients();
        initialised = true;
    }
}

double Engine::runSlot (Slot& s, double level, double thr, double rat, double kn, double makeupDb) noexcept
{
    // ---- compressor
    const double compTarget = cur.compOn ? compressorGainDb (level, thr, rat, kn) : 0.0;

    double shrinkCoeff = timeToCoefficient (cur.release, fs);
    if (cur.autoRelease > 0.0f)
    {
        const double k = cur.autoRelease * 0.01;
        const double factor = 1.0 + 3.0 * k * std::min (1.0, s.compSeconds / kAutoReleaseFullSeconds);
        shrinkCoeff = timeToCoefficient (cur.release * factor, fs);
    }
    s.compGain = smoothGainDb (s.compGain, compTarget, attackCoeff, shrinkCoeff);

    if (std::abs (s.compGain) > 0.1)
        s.compSeconds += 1.0 / fs;
    else
        s.compSeconds = 0.0;

    // ---- gate / expander
    double gateTarget = 0.0;
    if (cur.gateOn)
    {
        if (cur.gateMode == kGate)
        {
            if (level >= gateOpenDb)
            {
                s.gateIsOpen = true;
                s.holdLeft = holdSamples;
            }
            else if (s.gateIsOpen)
            {
                if (level >= gateCloseDb)
                    s.holdLeft = holdSamples; // between the thresholds: stay open
                else if (s.holdLeft > 0)
                    --s.holdLeft;
                else
                    s.gateIsOpen = false;
            }
            gateTarget = s.gateIsOpen ? 0.0 : static_cast<double> (cur.gateRange);
        }
        else
        {
            s.gateIsOpen = level >= gateOpenDb;
            if (! s.gateIsOpen)
                gateTarget = std::max (static_cast<double> (cur.gateRange),
                                       (1.0 - cur.expRatio) * (gateOpenDb - level));
        }
    }
    s.gateGain = smoothGainDb (s.gateGain, gateTarget, gateGrowCoeff, gateShrinkCoeff);

    return s.compGain + s.gateGain + makeupDb;
}

bool Engine::process (const Params& p, float* left, float* right, const float* scL, const float* scR,
                      int n, BlockMeters& meters) noexcept
{
    applyParams (p);

    const bool mono = p.mono;
    const int numCh = mono ? 1 : 2;
    const bool external = p.externalSidechain && scL != nullptr && scR != nullptr;
    const int key = mono ? static_cast<int> (kLeft) : p.keyMode;
    const bool dual = key == kDual && ! mono;
    const bool filterSc = p.filterMode != kWideband;
    const bool split = p.filterMode == kSplit;

    double nanProbe = 0.0;
    double compRed = 0.0, gateRed = 0.0, detMax = -200.0;
    double inPeak[2] { 0.0, 0.0 }, outPeak[2] { 0.0, 0.0 };

    for (int i = 0; i < n; ++i)
    {
        // ---- parameter smoothing
        const double gIn[2] { inGain[0].next(), inGain[1].next() };
        const double outV = outGain.next();
        const double mixV = mix.next();
        const double makeupV = makeup.next();
        const double thr = threshold.next();
        const double rat = ratio.next();
        const double kn = knee.next();
        filterFreq.next();
        filterQ.next();
        if (filterFreq.isSmoothing() || filterQ.isSmoothing())
            filterDirty = true;
        if (++coefCounter >= kCoefficientInterval)
        {
            coefCounter = 0;
            if (filterDirty)
                updateFilterCoefficients();
        }

        // ---- input
        const double rawIn[2] { static_cast<double> (left[i]), static_cast<double> (right[i]) };
        inPeak[0] = std::max (inPeak[0], std::abs (rawIn[0]));
        inPeak[1] = std::max (inPeak[1], std::abs (rawIn[1]));

        double x[2] { rawIn[0] * gIn[0], rawIn[1] * gIn[1] };
        if (mono)
            x[0] = x[1] = 0.5 * (x[0] + x[1]);

        // ---- sidechain: source, key routing, filter
        double s[2] { x[0], x[1] };
        if (external)
        {
            s[0] = scL[i];
            s[1] = scR[i];
            if (mono)
                s[0] = s[1] = 0.5 * (s[0] + s[1]);
        }
        if (key == kLeft)
            s[1] = s[0];
        else if (key == kRight)
            s[0] = s[1];

        double f[2] { 0.0, 0.0 };
        double level[2] { -200.0, -200.0 };
        for (int c = 0; c < numCh; ++c)
        {
            f[c] = scFilter[(size_t) c].process (s[c]);
            level[c] = detector[(size_t) c].process (filterSc ? f[c] : s[c]);
        }

        // ---- gain computation
        double gainDb[2];
        if (dual)
        {
            gainDb[0] = runSlot (slots[0], level[0], thr, rat, kn, makeupV);
            gainDb[1] = runSlot (slots[1], level[1], thr, rat, kn, makeupV);
        }
        else
        {
            const double lv = numCh == 2 ? std::max (level[0], level[1]) : level[0];
            gainDb[0] = gainDb[1] = runSlot (slots[0], lv, thr, rat, kn, makeupV);
        }

        const double linear0 = gainDb[0] == 0.0 ? 1.0 : dbToGain (gainDb[0]);
        const double linear1 = dual ? (gainDb[1] == 0.0 ? 1.0 : dbToGain (gainDb[1])) : linear0;
        const double lin[2] { linear0, linear1 };

        detMax = std::max (detMax, std::max (level[0], level[numCh - 1]));
        compRed = std::max (compRed, -std::min (slots[0].compGain, dual ? slots[1].compGain : slots[0].compGain));
        gateRed = std::max (gateRed, -std::min (slots[0].gateGain, dual ? slots[1].gateGain : slots[0].gateGain));

        // ---- audio path
        double y[2] { 0.0, 0.0 };
        for (int c = 0; c < numCh; ++c)
        {
            const double xd = delay[(size_t) c].process (x[c]);
            const double fa = audioFilter[(size_t) c].process (xd);
            const double wet = split ? (xd - fa) + lin[c] * fa : lin[c] * xd;
            double out = (wet * mixV + xd * (1.0 - mixV)) * outV;

            if (p.listen)
                out = filterSc ? f[c] : s[c];

            nanProbe += out - out; // stays 0 for finite values, becomes NaN otherwise
            out = std::clamp (out, -kOutputLimit, kOutputLimit);
            y[c] = out;
        }
        if (mono)
            y[1] = y[0];

        outPeak[0] = std::max (outPeak[0], std::abs (y[0]));
        outPeak[1] = std::max (outPeak[1], std::abs (y[1]));
        left[i] = static_cast<float> (y[0]);
        right[i] = static_cast<float> (y[1]);
    }

    if (! (nanProbe == 0.0))
    {
        reset();
        std::fill (left, left + n, 0.0f);
        std::fill (right, right + n, 0.0f);
        for (auto& v : slots)
            v = Slot {};
        meters = BlockMeters {};
        return false;
    }

    for (int c = 0; c < 2; ++c)
    {
        meters.inPeak[c] = std::max (meters.inPeak[c], inPeak[c]);
        meters.outPeak[c] = std::max (meters.outPeak[c], outPeak[c]);
    }
    meters.compReductionDb = std::max (meters.compReductionDb, compRed);
    meters.gateReductionDb = std::max (meters.gateReductionDb, gateRed);
    meters.detectorDb = std::max (meters.detectorDb, detMax);
    meters.gateOpen = slots[0].gateIsOpen;
    return true;
}
} // namespace ofx::compressorgate
