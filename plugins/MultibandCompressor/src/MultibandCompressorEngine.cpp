#include "MultibandCompressorEngine.h"

#include <ofx/dsp/Ballistics.h>
#include <ofx/dsp/GainComputer.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace ofx::multibandcompressor
{
using namespace ofx::dsp;

namespace
{
    constexpr double kRampMs = 20.0;
    constexpr double kDynRatio = 4.0;
    constexpr double kDbToNeper = 0.11512925464970229;
    constexpr double kThirdOctave = 1.2599210498948732;
    constexpr int kPartition = 512;

    int linearTaps (double fs) noexcept
    {
        int taps = (int) std::lround (2047.0 * fs / 44100.0);
        taps = std::clamp (taps, 1023, 4095);
        return taps | 1;
    }
} // namespace

Engine::~Engine()
{
    stopWorker();
}

int Engine::linearLatency (double sampleRate) noexcept
{
    return (linearTaps (sampleRate) - 1) / 2 + kPartition;
}

int Engine::lookaheadSamples (float lookaheadMs, double sampleRate) noexcept
{
    return (int) std::lround (std::clamp ((double) lookaheadMs, 0.0, kMaxLookaheadMs) * 0.001 * sampleRate);
}

void Engine::effectiveCrossovers (const Params& p, double sampleRate, double* out) noexcept
{
    const int nb = std::clamp (p.bands, 2, kMaxBands);
    double prev = 0.0;
    for (int i = 0; i < 5; ++i)
    {
        double f = std::clamp ((double) p.xover[i], 20.0, 20000.0);
        if (i > 0)
            f = std::max (f, prev * kThirdOctave);
        const int remaining = std::max (0, (nb - 2) - i);
        f = std::min (f, 0.45 * sampleRate / std::pow (kThirdOctave, remaining));
        out[i] = f;
        prev = f;
    }
}

// ------------------------------------------------------------------------------------------ worker
void Engine::startWorker()
{
    quit = false;
    worker = std::thread ([this] { workerLoop(); });
}

void Engine::stopWorker()
{
    quit = true;
    if (worker.joinable())
        worker.join();
}

void Engine::workerLoop()
{
    std::array<double, 5> applied { 0, 0, 0, 0, 0 };
    bool first = true;
    while (! quit)
    {
        std::this_thread::sleep_for (std::chrono::milliseconds (10));
        if (! linearReady)
            continue;
        std::array<double, 5> target;
        for (size_t i = 0; i < 5; ++i)
            target[i] = linearTarget[i].load();
        bool changed = first;
        for (size_t i = 0; i < 5; ++i)
            changed = changed || std::abs (target[i] - applied[i]) > 1.0e-4 * target[i];
        if (! changed)
            continue;
        std::lock_guard<std::mutex> lock (designMutex);
        if (quit || ! linearReady)
            continue;
        if (linear.setFrequencies (std::vector<double> (target.begin(), target.end())))
        {
            applied = target;
            first = false;
        }
    }
}

// ------------------------------------------------------------------------------------------ setup
void Engine::prepare (double sampleRate, int maxBlockSize)
{
    stopWorker();
    linearReady = false;

    fs = sampleRate;
    maxBlock = std::max (1, maxBlockSize);
    linLatency = linearLatency (fs);

    Params defaults;
    double f[5];
    effectiveCrossovers (defaults, fs, f);
    for (size_t i = 0; i < 5; ++i)
    {
        const double t = i < 3 ? f[i] : 0.49 * fs;
        linearTarget[i] = t;
    }
    linear.prepare (fs, 2, kMaxBands, linearTaps (fs), kPartition);
    {
        std::lock_guard<std::mutex> lock (designMutex);
        std::vector<double> init;
        for (size_t i = 0; i < 5; ++i)
            init.push_back (linearTarget[i].load());
        linear.setFrequencies (init);
    }

    for (auto& c : audioXo)
        c.prepare (fs, 4);
    for (auto& c : detXo)
        c.prepare (fs, 4);
    bandsApplied = 0;
    xoverApplied = { 0, 0, 0, 0, 0 };

    const int maxLa = lookaheadSamples ((float) kMaxLookaheadMs, fs) + 2;
    for (auto& d : inputDelay)
        d.prepare (maxLa);
    for (auto& d : dryDelay)
        d.prepare (linLatency + maxLa);

    const auto lp = makeBiquadCoeffs (BiquadType::LowPass, fs, 200.0, 0.70710678118654752);
    for (auto& b : band)
    {
        b.env.prepare (fs);
        b.ring.prepare (linLatency);
        b.smoothLp.setCoeffs (lp);
        b.staticGain.prepare (fs, kRampMs);
    }
    for (auto& d : dyn)
    {
        for (auto& s : d.detector)
            s.prepare (fs);
        for (auto& s : d.bell)
            s.prepare (fs);
        for (auto& s : d.listen)
            s.prepare (fs);
        d.env.prepare (fs);
        d.env.setHoldMs (6.0);
        d.ring.prepare (linLatency);
        d.staticGain.prepare (fs, kRampMs);
    }
    mixSm.prepare (fs, kRampMs);
    outSm.prepare (fs, kRampMs);

    for (auto& v : xs)
        v.assign ((size_t) maxBlock, 0.0);
    for (auto& v : scs)
        v.assign ((size_t) maxBlock, 0.0);
    for (auto& v : dly)
        v.assign ((size_t) maxBlock, 0.0);
    for (auto& v : dlyF)
        v.assign ((size_t) maxBlock, 0.0f);
    for (auto& v : linOut)
        v.assign ((size_t) maxBlock, 0.0f);

    initialised = false;
    reset();
    linearReady = true;
    startWorker();
}

void Engine::reset() noexcept
{
    linear.reset();
    for (auto& c : audioXo)
        c.reset();
    for (auto& c : detXo)
        c.reset();
    for (auto& d : inputDelay)
        d.reset();
    for (auto& d : dryDelay)
        d.reset();
    for (auto& b : band)
    {
        b.env.reset();
        b.ring.reset();
        b.smoothLp.reset();
        b.gain = b.compSeconds = 0.0;
    }
    for (auto& d : dyn)
    {
        for (auto& s : d.detector)
            s.reset();
        for (auto& s : d.bell)
            s.reset();
        for (auto& s : d.listen)
            s.reset();
        d.env.reset();
        d.ring.reset();
        d.gain = 0.0;
        d.appliedGain = 1.0e9;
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

    setT (mixSm, std::clamp ((double) p.mix, 0.0, 100.0) * 0.01);
    setT (outSm, dbToGain (p.outGain));

    const int nb = std::clamp (p.bands, 2, kMaxBands);
    if (nb != bandsApplied)
    {
        bandsApplied = nb;
        for (auto& c : audioXo)
            c.prepare (fs, nb);
        for (auto& c : detXo)
            c.prepare (fs, nb);
        xoverApplied = { 0, 0, 0, 0, 0 };
    }

    double f[5];
    effectiveCrossovers (p, fs, f);
    for (int i = 0; i < nb - 1; ++i)
        if (std::abs (f[i] - xoverApplied[(size_t) i]) > 1.0e-4 * f[i])
        {
            xoverApplied[(size_t) i] = f[i];
            for (auto& c : audioXo)
                c.setFrequency (i, f[i]);
            for (auto& c : detXo)
                c.setFrequency (i, f[i]);
        }
    for (int i = 0; i < 5; ++i)
        linearTarget[(size_t) i] = i < nb - 1 ? f[i] : 0.49 * fs;

    for (int b = 0; b < kMaxBands; ++b)
    {
        setT (band[(size_t) b].staticGain, p.band[b].gain);
        const double lo = b == 0 ? 20.0 : f[b - 1];
        band[(size_t) b].env.setHoldMs (std::clamp (1200.0 / lo, 4.0, 25.0));
    }

    for (int d = 0; d < kNumDyn; ++d)
    {
        auto& s = dyn[(size_t) d];
        const auto& dp = p.dyn[d];
        setT (s.staticGain, dp.gain);
        const double fc = std::clamp ((double) dp.freq, 20.0, 0.45 * fs), q = std::clamp ((double) dp.q, 0.3, 10.0);
        if (fc != s.freqApplied || q != s.qApplied)
        {
            s.freqApplied = fc;
            s.qApplied = q;
            s.appliedGain = 1.0e9; // force a bell update
            for (auto& v : s.detector)
                v.set (SvfFilter::Mode::BandPass, fc, q);
            for (auto& v : s.listen)
                v.set (SvfFilter::Mode::BandPass, fc, q);
        }
    }
    initialised = true;
}

double Engine::gainTarget (double level, double thr, double ratio, double range, double knee) const noexcept
{
    double g = compressorGainDb (level, thr, ratio, knee); // <= 0 for ratio > 1
    // Range moves in 0.1 dB steps. Snapping to a step can leave a tiny residue instead of an exact 0
    // (-24 + 0.1f * 240 computed with a fused multiply-add, as on ARM), so anything within half a
    // step of 0 counts as 0 ("no limit"); a residue of +3.6e-7 dB would otherwise stop all reduction.
    constexpr double kRangeZero = 0.05;
    if (range > kRangeZero)
        return std::min (-g, range);
    const double maxReduction = range >= -kRangeZero ? 24.0 : -range;
    return std::max (g, -maxReduction);
}

// ------------------------------------------------------------------------------------------ process
bool Engine::process (const Params& p, float* left, float* right, const float* scL, const float* scR, int n,
                      BlockMeters& meters) noexcept
{
    applyParams (p);

    const int nb = std::clamp (p.bands, 2, kMaxBands);
    const bool linearMode = p.xoverMode == kLinearPhase;
    const bool external = p.scSource == kExternal && scL != nullptr && scR != nullptr;
    const int la = lookaheadSamples (p.lookahead, fs);
    const int gainDelay = linearMode ? linLatency : 0;
    const int dryDelaySamples = gainDelay + la;
    for (auto& d : inputDelay)
        d.setDelay (la);
    for (auto& d : dryDelay)
        d.setDelay (dryDelaySamples);

    bool anySolo = false, anyDynSolo = false;
    for (int b = 0; b < nb; ++b)
        anySolo = anySolo || p.band[b].solo;
    for (int d = 0; d < kNumDyn; ++d)
        anyDynSolo = anyDynSolo || (p.dyn[d].on && p.dyn[d].solo);

    double attackCoeff[kMaxBands], releaseMs[kMaxBands], releaseCoeff[kMaxBands];
    for (int b = 0; b < kMaxBands; ++b)
    {
        attackCoeff[b] = timeToCoefficient (p.band[b].attack, fs);
        releaseMs[b] = p.band[b].release;
        releaseCoeff[b] = timeToCoefficient (releaseMs[b], fs);
    }
    double dynAttack[kNumDyn], dynRelease[kNumDyn];
    for (int d = 0; d < kNumDyn; ++d)
    {
        dynAttack[d] = timeToCoefficient (p.dyn[d].attack, fs);
        dynRelease[d] = timeToCoefficient (p.dyn[d].release, fs);
    }

    double nanProbe = 0.0;
    double inPeak[2] { 0.0, 0.0 }, outPeak[2] { 0.0, 0.0 };
    double bandGr[kMaxBands] {}, dynGr[kNumDyn] {};

    for (int start = 0; start < n; start += maxBlock)
    {
        const int m = std::min (maxBlock, n - start);
        float* L = left + start;
        float* R = right + start;

        // ---- pass 1: sanitise, mono sum, sidechain, look-ahead delay, linear-phase split
        for (int i = 0; i < m; ++i)
        {
            double x[2] { (double) L[i], (double) R[i] };
            for (auto& v : x)
                if (! std::isfinite (v))
                    v = 0.0;
            inPeak[0] = std::max (inPeak[0], std::abs (x[0]));
            inPeak[1] = std::max (inPeak[1], std::abs (x[1]));
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            double sc[2] { x[0], x[1] };
            if (external)
            {
                sc[0] = (double) scL[start + i];
                sc[1] = (double) scR[start + i];
                for (auto& v : sc)
                    if (! std::isfinite (v))
                        v = 0.0;
                if (p.mono)
                    sc[0] = sc[1] = 0.5 * (sc[0] + sc[1]);
            }
            for (int c = 0; c < 2; ++c)
            {
                xs[c][(size_t) i] = x[c];
                scs[c][(size_t) i] = sc[c];
                const double d = inputDelay[(size_t) c].process (x[c]);
                dly[c][(size_t) i] = d;
                dlyF[c][(size_t) i] = (float) d;
            }
        }
        if (linearMode)
        {
            const float* in[2] { dlyF[0].data(), dlyF[1].data() };
            float* out[2 * kMaxBands];
            for (int k = 0; k < 2 * kMaxBands; ++k)
                out[k] = linOut[k].data();
            linear.process (in, out, m);
        }

        // ---- pass 2
        for (int i = 0; i < m; ++i)
        {
            const double mixV = mixSm.next();
            const double outV = outSm.next();
            const size_t si = (size_t) i;

            // detection split
            double dL[kMaxBands] {}, dR[kMaxBands] {};
            detXo[0].process (scs[0][si], dL);
            detXo[1].process (scs[1][si], dR);
            const double wide = std::max (std::abs (scs[0][si]), std::abs (scs[1][si]));

            // audio split
            double aS[2][kMaxBands] {};
            if (linearMode)
            {
                for (int c = 0; c < 2; ++c)
                {
                    for (int b = 0; b < nb - 1; ++b)
                        aS[c][b] = (double) linOut[(size_t) (c * kMaxBands + b)][si];
                    double rest = 0.0;
                    for (int b = nb - 1; b < kMaxBands; ++b)
                        rest += (double) linOut[(size_t) (c * kMaxBands + b)][si];
                    aS[c][nb - 1] = rest;
                }
            }
            else
            {
                audioXo[0].process (dly[0][si], aS[0]);
                audioXo[1].process (dly[1][si], aS[1]);
            }

            double y[2] { 0.0, 0.0 };
            for (int b = 0; b < nb; ++b)
            {
                auto& bs = band[(size_t) b];
                const auto& bp = p.band[b];
                const double sig = bp.sc == kScBand ? std::max (std::abs (dL[b]), std::abs (dR[b])) : wide;
                const double level = gainToDb (bs.env.process (sig));
                const double target = gainTarget (level, bp.thr, bp.ratio, bp.range, p.knee);

                double relCoeff = releaseCoeff[b];
                if (p.releaseMode == kAuto && bs.compSeconds > 0.0)
                    relCoeff = timeToCoefficient (releaseMs[b] * (1.0 + 3.0 * std::min (1.0, bs.compSeconds)), fs);
                bs.gain = smoothGainDb (bs.gain, target, attackCoeff[b], relCoeff);
                if (std::abs (bs.gain) > 0.1)
                    bs.compSeconds += 1.0 / fs;
                else
                    bs.compSeconds = 0.0;

                double dyn_g = bs.gain;
                if (p.character == kSmooth)
                    dyn_g = flushTiny (bs.smoothLp.process (bs.gain));
                bandGr[b] = std::max (bandGr[b], std::abs (dyn_g));

                const double sg = bs.staticGain.next();
                double total = bp.bypass ? 0.0 : dyn_g + sg;
                total = bs.ring.process (total, gainDelay);
                const double lin = total == 0.0 ? 1.0 : std::exp (total * kDbToNeper);

                double mult = lin;
                if (bp.mute || (anySolo && ! bp.solo))
                    mult = 0.0;
                y[0] += aS[0][b] * mult;
                y[1] += aS[1][b] * mult;
            }
            for (int b = nb; b < kMaxBands; ++b)
                band[(size_t) b].staticGain.next();

            // ---- floating dynamic bands
            double listenOut[2] { 0.0, 0.0 };
            for (int d = 0; d < kNumDyn; ++d)
            {
                auto& ds = dyn[(size_t) d];
                const auto& dp = p.dyn[d];
                const double sg = ds.staticGain.next();
                if (! dp.on)
                    continue;
                const double det0 = ds.detector[0].process (scs[0][si]);
                const double det1 = ds.detector[1].process (scs[1][si]);
                const double level = gainToDb (ds.env.process (std::max (std::abs (det0), std::abs (det1))));
                const double target = gainTarget (level, dp.thr, kDynRatio, dp.range, p.knee);
                ds.gain = smoothGainDb (ds.gain, target, dynAttack[d], dynRelease[d]);
                dynGr[d] = std::max (dynGr[d], std::abs (ds.gain));
                const double total = sg + ds.ring.process (ds.gain, gainDelay);
                if (--ds.updateTimer <= 0)
                {
                    ds.updateTimer = 8;
                    if (std::abs (total - ds.appliedGain) > 0.005)
                    {
                        ds.appliedGain = total;
                        for (auto& v : ds.bell)
                            v.set (SvfFilter::Mode::Bell, ds.freqApplied, ds.qApplied, total);
                    }
                }
                if (anyDynSolo && dp.solo)
                    for (int c = 0; c < 2; ++c)
                        listenOut[c] += ds.listen[(size_t) c].process (y[c]);
                for (int c = 0; c < 2; ++c)
                    y[c] = ds.bell[(size_t) c].process (y[c]);
            }
            if (anyDynSolo)
                y[0] = listenOut[0], y[1] = listenOut[1];

            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                const double dry = dryDelay[(size_t) c].process (xs[c][si]);
                double v = (y[c] * mixV + dry * (1.0 - mixV)) * outV;
                nanProbe += v - v;
                v = std::clamp (v, -kOutputLimit, kOutputLimit);
                outPeak[c] = std::max (outPeak[c], std::abs (v));
                o[c] = v;
            }
            if (p.mono)
                o[1] = o[0];
            L[i] = (float) o[0];
            R[i] = (float) o[1];
        }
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
    for (int b = 0; b < kMaxBands; ++b)
        meters.bandGainDb[b] = std::max (meters.bandGainDb[b], bandGr[b]);
    for (int d = 0; d < kNumDyn; ++d)
        meters.dynGainDb[d] = std::max (meters.dynGainDb[d], dynGr[d]);
    return true;
}
} // namespace ofx::multibandcompressor
