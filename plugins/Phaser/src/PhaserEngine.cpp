#include "PhaserEngine.h"

#include <cmath>

namespace ofx::phaser
{
namespace
{
    dsp::LfoShape toShape (int waveform) noexcept
    {
        switch (waveform)
        {
            case kTriangle: return dsp::LfoShape::Triangle;
            case kSawUp: return dsp::LfoShape::SawUp;
            case kSawDown: return dsp::LfoShape::SawDown;
            case kSquare: return dsp::LfoShape::Square;
            case kRandom: return dsp::LfoShape::SmoothRandom;
            default: return dsp::LfoShape::Sine;
        }
    }

    constexpr double kDiffuserMs[4] = { 1.7, 2.9, 4.3, 6.1 };
} // namespace

double Engine::notchFrequency (double minF, double maxF, int notches, int k, double s) noexcept
{
    const double step = std::log (maxF / minF) / (double) notches;
    return minF * std::exp (((double) k + s) * step);
}

double Engine::stageQ (double minF, double maxF, int notches) noexcept
{
    const double ratio = std::exp (std::log (maxF / minF) / (double) notches);
    return std::clamp (3.0 / std::max (ratio - 1.0, 1.0e-3), 0.8, 16.0);
}

void Engine::stageGeometry (double fs, double minF, double maxF, int notches, double& f0, double& step) noexcept
{
    constexpr double kPi = 3.14159265358979323846;
    const double L = std::log (maxF / minF);
    const double q = stageQ (minF, maxF, notches);
    auto warp = [fs] (double f) { return fs > 0.0 ? std::tan (kPi * std::min (f, 0.499 * fs) / fs) : f; };

    // Total phase (radians, <= 0) of the cascade at hz for stages at f0 * exp (j * st), j = 0 .. N-1.
    auto phase = [&] (double hz, double first, double st)
    {
        const double wh = warp (hz);
        double total = 0.0;
        for (int j = 0; j < notches; ++j)
        {
            const double x = wh / warp (first * std::exp ((double) j * st));
            total -= 2.0 * std::atan2 (x / q, 1.0 - x * x);
        }
        return total;
    };

    // The lowest notch is where the phase crosses -pi; by symmetry the highest notch is pulled by the same
    // amount (in log frequency), so one solution serves both ends.
    double d = 0.0;
    for (int it = 0; it < 6; ++it)
    {
        const double st = (L - 2.0 * d) / (double) notches;
        double lo = 0.0, hi = std::min (0.45 * L, 1.5); // stage-0 offset above minF (log)
        for (int b = 0; b < 40; ++b)
        {
            const double mid = 0.5 * (lo + hi);
            if (phase (minF, minF * std::exp (mid), st) > -kPi) // not yet at -pi: the stages are too high
                hi = mid;
            else
                lo = mid;
        }
        d = 0.5 * (lo + hi);
    }
    d = std::min (d, 0.45 * L);
    f0 = minF * std::exp (d);
    step = (L - 2.0 * d) / (double) notches;
}

double Engine::runNotches (Chan& c, double y, int notches) noexcept
{
    for (int k = 0; k < notches; ++k)
        y = c.stage[(size_t) k].process (y);
    return y;
}

double Engine::runClassic (Chan& c, double y, double a, int stages) noexcept
{
    for (int k = 0; k < stages; ++k)
        y = c.ap[(size_t) k].process (y, a);
    return y;
}

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    fadeStep = 1.0 / (0.020 * fs);
    smooth = std::exp (-1.0 / (0.03 * fs));
    for (size_t c = 0; c < 2; ++c)
    {
        auto& ch = chan[c];
        for (auto& s : ch.stage)
            s.prepare (fs);
        ch.pre.prepare ((int) std::ceil (0.052 * fs) + 8);
        ch.fbLine.prepare ((int) std::ceil (0.052 * fs) + 8);
        for (size_t i = 0; i < ch.diffuser.size(); ++i)
            ch.diffuser[i].buf.assign ((size_t) std::max (2.0, std::round (kDiffuserMs[i] * (c == 0 ? 1.0 : 1.07) * 0.001 * fs)), 0.0);
        ch.hp.prepare (fs);
        ch.lp.prepare (fs);
        ch.lfo.prepare (fs);
        ch.lfo.setSeed (c == 0 ? 4242u : 9191u);
        ch.dc.prepare (fs);
    }
    reset();
}

void Engine::reset()
{
    for (auto& ch : chan)
    {
        for (auto& s : ch.stage)
            s.reset();
        for (auto& a : ch.ap)
            a.z = 0.0;
        ch.pre.reset();
        ch.fbLine.reset();
        for (auto& d : ch.diffuser)
            std::fill (d.buf.begin(), d.buf.end(), 0.0);
        ch.hp.reset();
        ch.lp.reset();
        ch.dc.reset();
        ch.lfo.reset();
        ch.fbPrev = 0.0;
        ch.sweep = 0.5;
    }
    hpLast = lpLast = -1.0;
    fade = -1.0;
    firstBlock = true;
}

void Engine::updateStages (Chan& c, const Params& p, double s) noexcept
{
    // The N notches (against the dry signal) sit where the summed phase of the cascade crosses an odd multiple of
    // 180 degrees; with the stage Q tied to the notch spacing they land within a few percent of the stage centres.
    const double q = stageQ (p.minFreq, p.maxFreq, p.notches);
    if (p.minFreq != geoMin || p.maxFreq != geoMax || p.notches != geoN || fs != geoFs)
    {
        stageGeometry (fs, p.minFreq, p.maxFreq, p.notches, geoF0, geoStep);
        geoMin = p.minFreq;
        geoMax = p.maxFreq;
        geoN = p.notches;
        geoFs = fs;
    }
    for (int k = 0; k < p.notches; ++k)
        c.stage[(size_t) k].set (dsp::SvfFilter::Mode::AllPass, geoF0 * std::exp (((double) k + s) * geoStep), q);
}

void Engine::process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                      BlockMeters& meters)
{
    const Chain wanted { p.classic, std::clamp (p.stages, 2, kMaxStages) };
    if (firstBlock)
    {
        now = wanted;
        fade = -1.0;
        mixSm = p.mix;
        gainSm = p.gain;
        firstBlock = false;
        for (auto& c : chan)
            updateStages (c, p, p.sweepHold >= 0.0 ? std::min (p.sweepHold, 1.0) : 0.5);
    }

    if (p.fbLowCut != hpLast || p.fbHighCut != lpLast)
    {
        hpLast = p.fbLowCut;
        lpLast = p.fbHighCut;
        for (auto& c : chan)
        {
            c.hp.set (dsp::SvfFilter::Mode::HighPass, std::max (p.fbLowCut, 10.0), 0.7071);
            c.lp.set (dsp::SvfFilter::Mode::LowPass, std::min (p.fbHighCut, 0.45 * fs), 0.7071);
        }
    }
    const bool useHp = p.fbLowCut > 21.0, useLp = p.fbHighCut < 19000.0;

    const double beats = util::syncBeats (p.sync);
    for (size_t c = 0; c < 2; ++c)
    {
        auto& lfo = chan[c].lfo;
        lfo.setShape (toShape (p.waveform));
        lfo.setPhaseOffset (c == 1 ? p.stereoDegrees / 360.0 : 0.0);
        if (beats > 0.0)
        {
            lfo.setTempoSync (tempo.bpm, beats);
            if (tempo.playing && tempo.hasPpq && ! p.pause)
                lfo.lockToPpq (tempo.ppq, beats);
        }
        else
            lfo.setFrequency (p.rate);
    }

    const double preSamples = p.preDelayMs * 0.001 * fs;
    const double fbSamples = p.fbDelayMs * 0.001 * fs;
    const double diffG = 0.65 * p.fbDensity;
    const double loopGain = p.feedback * (1.0 - 0.5 * p.fbDecay);
    const double mixTarget = p.mix, gainTarget = p.gain;

    for (int i = 0; i < numSamples; ++i)
    {
        double in[2] = { util::finiteOrZero ((double) left[i]), util::finiteOrZero ((double) right[i]) };
        if (p.mono)
            in[0] = in[1] = 0.5 * (in[0] + in[1]);
        meters.inPeak[0] = std::max (meters.inPeak[0], std::abs (in[0]));
        meters.inPeak[1] = std::max (meters.inPeak[1], std::abs (in[1]));

        // a change of structure or of the number of stages is cross faded
        if (fade < 0.0 && (wanted.classic != now.classic || (wanted.classic && wanted.stages != now.stages)))
        {
            next = wanted;
            fade = 0.0;
            for (auto& ch : chan)
            {
                if (next.classic)
                    for (int k = now.classic ? now.stages : 0; k < kMaxStages; ++k)
                        ch.ap[(size_t) k].z = 0.0;
                else
                {
                    for (auto& s : ch.stage)
                        s.reset();
                    updateStages (ch, p, ch.sweep);
                }
            }
        }
        const bool useNotches = ! now.classic || (fade >= 0.0 && ! next.classic);
        const bool useClassic = now.classic || (fade >= 0.0 && next.classic);

        mixSm = mixTarget + smooth * (mixSm - mixTarget);
        gainSm = gainTarget + smooth * (gainSm - gainTarget);

        double out[2];
        for (size_t c = 0; c < 2; ++c)
        {
            auto& ch = chan[c];
            if (p.sweepHold >= 0.0)
                ch.sweep = std::min (p.sweepHold, 1.0);
            else if (! p.pause)
            {
                const double l = ch.lfo.next();
                ch.sweep = 0.5 + 0.5 * p.depth * l;
            }
            if (useNotches && i % kControlInterval == 0)
                updateStages (ch, p, ch.sweep);

            // pre-delay (read before write: exactly preSamples)
            double x = in[c];
            if (preSamples >= 1.0)
            {
                const double d = ch.pre.read (std::min (preSamples, (double) ch.pre.getMaxDelay()));
                ch.pre.write (x);
                ch.pre.advance();
                x = d;
            }
            else
            {
                ch.pre.write (x);
                ch.pre.advance();
            }

            double y = x + ch.fbPrev;
            // classic: the corner all stages share moves between the two ends of the range
            const double a = useClassic ? AllPass1::coefficient (fs, p.minFreq * std::pow (p.maxFreq / p.minFreq, ch.sweep)) : 0.0;
            if (fade < 0.0)
                y = now.classic ? runClassic (ch, y, a, now.stages) : runNotches (ch, y, p.notches);
            else if (now.classic && next.classic)
            {
                // two taps of the same chain
                double from = y, to = y;
                for (int k = 0; k < std::max (now.stages, next.stages); ++k)
                {
                    y = ch.ap[(size_t) k].process (y, a);
                    if (k == now.stages - 1)
                        from = y;
                    if (k == next.stages - 1)
                        to = y;
                }
                y = from + fade * (to - from);
            }
            else
            {
                const double from = now.classic ? runClassic (ch, y, a, now.stages) : runNotches (ch, y, p.notches);
                const double to = next.classic ? runClassic (ch, y, a, next.stages) : runNotches (ch, y, p.notches);
                y = from + fade * (to - from);
            }

            // feedback path: delay -> diffusion -> filters -> gain -> dc block -> limiter
            double f = y;
            if (fbSamples >= 1.0)
            {
                const double d = ch.fbLine.read (std::min (fbSamples, (double) ch.fbLine.getMaxDelay()));
                ch.fbLine.write (y);
                ch.fbLine.advance();
                f = d;
            }
            else
            {
                ch.fbLine.write (y);
                ch.fbLine.advance();
            }
            if (diffG > 0.0)
                for (auto& d : ch.diffuser)
                    f = d.process (f, diffG);
            if (useHp)
                f = ch.hp.process (f);
            if (useLp)
                f = ch.lp.process (f);
            ch.fbPrev = util::softLimit (ch.dc.process (f * loopGain));

            double o = p.wetMode == kWetOnly ? y : in[c] * (1.0 - mixSm) + y * mixSm;
            o = util::safetyClip (o * gainSm);
            if (! std::isfinite (o))
            {
                reset();
                o = 0.0;
            }
            out[c] = o;
        }
        if (fade >= 0.0 && (fade += fadeStep) >= 1.0)
        {
            now = next;
            fade = -1.0;
        }
        if (p.mono)
            out[0] = out[1] = 0.5 * (out[0] + out[1]);
        meters.outPeak[0] = std::max (meters.outPeak[0], std::abs (out[0]));
        meters.outPeak[1] = std::max (meters.outPeak[1], std::abs (out[1]));
        left[i] = (float) out[0];
        right[i] = (float) out[1];
    }
}
} // namespace ofx::phaser
