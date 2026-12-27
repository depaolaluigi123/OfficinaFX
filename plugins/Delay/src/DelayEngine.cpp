#include "DelayEngine.h"

namespace ofx::delay
{
namespace
{
    constexpr double kTwoPi = dsp::kTwoPi;

    inline void advancePhase (double& phase, double hz, double fs) noexcept
    {
        phase += hz / fs;
        phase -= std::floor (phase);
    }

    /** Extra wow and flutter of the Tape character, in samples (a few tenths of a millisecond). */
    inline double tapeWobble (double wowPhase, double flutterPhase, double fs) noexcept
    {
        return 0.001 * fs * (0.7 * std::sin (kTwoPi * wowPhase) + 0.06 * std::sin (kTwoPi * flutterPhase));
    }
} // namespace

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    maxDelaySamples = std::ceil ((kMaxTimeSeconds + 0.05) * fs);
    smoothCoeff = std::exp (-1.0 / (0.04 * fs));
    const int size = (int) maxDelaySamples + 8;

    for (auto& c : chan)
    {
        // backwards playback reads up to twice the delay time (plus modulation)
        c.line.prepare (2 * size + (int) (0.05 * fs));
        c.backwards.prepare (fs);
        c.loop.prepare (fs);
    }
    reverseStep = 1.0 / (0.030 * fs);
    tapLine.prepare (size);
    tapLoop.prepare (fs);
    for (auto& t : tapState)
    {
        t.character.prepare (fs);
        t.filter.prepare (fs);
    }
    for (auto& x : crossover)
        x.prepare (fs, 3);
    for (auto& b : band)
        for (auto& c : b)
        {
            c.line.prepare (size);
            c.loop.prepare (fs);
        }
    mixSm.prepare (fs, 20.0);
    gainSm.prepare (fs, 20.0);
    reset();
}

void Engine::reset()
{
    clearEngineState (-1);
    firstBlock = true;
    wasFrozen = false;
    duckEnv = 0.0;
    lastEngine = -1;
}

void Engine::clearEngineState (int engine)
{
    const bool all = engine < 0;
    if (all || engine == kSingle || engine == kPingPong)
        for (auto& c : chan)
        {
            c.line.reset();
            c.backwards.reset();
            c.loop.reset();
            c.wowPhase = c.flutterPhase = 0.0;
        }
    if (all || engine == kMultiTap)
    {
        tapLine.reset();
        tapLoop.reset();
        for (auto& t : tapState)
        {
            t.character.reset();
            t.filter.reset();
        }
    }
    if (all || engine == kMultiband)
    {
        for (auto& x : crossover)
            x.reset();
        for (auto& b : band)
            for (auto& c : b)
            {
                c.line.reset();
                c.loop.reset();
            }
    }
    firstBlock = true; // snap the delay times of the (re)started engine
}

double Engine::timeToSamples (double ms, int sync, const dsp::HostTempo& tempo) const noexcept
{
    if (sync > 0)
        return dsp::beatsToSamples (tempo.bpm, util::syncBeats (sync), fs);
    return ms * 0.001 * fs;
}

void Engine::configureLoops (const Params& p) noexcept
{
    for (auto& c : chan)
        c.loop.filter.configure (p.hiPass, p.loPass);
    tapLoop.filter.configure (p.hiPass, p.loPass);
    for (auto& b : band)
        for (auto& c : b)
            c.loop.filter.configure (p.hiPass, p.loPass);
}

// ---------------------------------------------------------------------------------------------- block
void Engine::process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                      BlockMeters& meters)
{
    if (p.engine != lastEngine)
    {
        clearEngineState (p.engine);
        lastEngine = p.engine;
    }
    configureLoops (p);

    // ---- block-rate targets
    const bool freezing = p.freeze;
    if (freezing && ! wasFrozen)
    {
        for (size_t c = 0; c < 2; ++c)
            latchedDelay[c] = chan[c].delaySm;
        for (size_t t = 0; t < tapState.size(); ++t)
            tapState[t].latched = tapState[t].delaySm;
        for (size_t b = 0; b < bandDelaySm.size(); ++b)
            bandLatched[b] = bandDelaySm[b];
    }
    wasFrozen = freezing;

    stereoTarget[0] = clampDelay (timeToSamples (p.timeMs, p.sync, tempo));
    stereoTarget[1] = clampDelay (stereoTarget[0] * (p.engine == kPingPong ? p.offset : 1.0));
    const double grid = dsp::beatsToSamples (tempo.bpm, 0.25, fs);
    for (int t = 0; t <= kNumTaps; ++t)
    {
        const auto& tp = t < kNumTaps ? p.taps[(size_t) t] : p.fbTap;
        double d = timeToSamples (tp.timeMs, tp.sync, tempo);
        if (p.snap && tp.sync == 0)
            d = std::max (grid, std::round (d / grid) * grid);
        tapTarget[(size_t) t] = clampDelay (d);
    }
    for (int b = 0; b < kNumBands; ++b)
        bandTarget[(size_t) b] = clampDelay (timeToSamples (p.bands[(size_t) b].timeMs, p.bands[(size_t) b].sync, tempo));

    if (freezing)
    {
        stereoTarget[0] = latchedDelay[0];
        stereoTarget[1] = latchedDelay[1];
        for (size_t t = 0; t < tapState.size(); ++t)
            tapTarget[t] = tapState[t].latched;
        for (size_t b = 0; b < bandTarget.size(); ++b)
            bandTarget[b] = bandLatched[b];
    }

    if (p.engine == kMultiband && (p.split1 != lastSplit1 || p.split2 != lastSplit2))
    {
        lastSplit1 = p.split1;
        lastSplit2 = p.split2;
        const double s2 = std::max (p.split2, p.split1 * 1.2);
        for (auto& x : crossover)
        {
            x.setFrequency (0, p.split1);
            x.setFrequency (1, s2);
        }
    }

    if (firstBlock)
    {
        for (size_t c = 0; c < 2; ++c)
            chan[c].delaySm = stereoTarget[c];
        for (size_t t = 0; t < tapState.size(); ++t)
            tapState[t].delaySm = tapTarget[t];
        for (size_t b = 0; b < bandDelaySm.size(); ++b)
            bandDelaySm[b] = bandTarget[b];
        reverseMix = p.reverse ? 1.0 : 0.0;
        mixSm.setCurrent (p.mix);
        gainSm.setCurrent (p.outGain);
        firstBlock = false;
    }
    mixSm.setTarget (p.mix);
    gainSm.setTarget (p.outGain);

    const double duckAttack = std::exp (-1.0 / (0.003 * fs));
    const double duckRelease = std::exp (-1.0 / (std::max (1.0, p.duckReleaseMs) * 0.001 * fs));

    for (int i = 0; i < numSamples; ++i)
    {
        double inL = util::finiteOrZero ((double) left[i]);
        double inR = util::finiteOrZero ((double) right[i]);
        if (p.mono)
            inL = inR = 0.5 * (inL + inR);

        meters.inPeak[0] = std::max (meters.inPeak[0], std::abs (inL));
        meters.inPeak[1] = std::max (meters.inPeak[1], std::abs (inR));

        // ducking envelope (peak follower with fixed attack and adjustable release)
        const double level = std::max (std::abs (inL), std::abs (inR));
        duckEnv = level > duckEnv ? level + duckAttack * (duckEnv - level) : level + duckRelease * (duckEnv - level);
        duckEnv = dsp::flushTiny (duckEnv);
        const double duckGain = 1.0 - p.duck * std::min (1.0, duckEnv * 3.0);
        meters.duckReduction = std::max (meters.duckReduction, 1.0 - duckGain);

        double wetL = 0.0, wetR = 0.0;
        switch (p.engine)
        {
            case kMultiTap: processMultiTap (p, inL, inR, wetL, wetR); break;
            case kMultiband: processMultiband (p, inL, inR, wetL, wetR); break;
            default: processStereo (p, inL, inR, wetL, wetR); break;
        }

        if (! std::isfinite (wetL) || ! std::isfinite (wetR))
        {
            clearEngineState (-1);
            wetL = wetR = 0.0;
        }

        // stereo width (mid/side), polarity, ducking
        const double mid = 0.5 * (wetL + wetR), side = 0.5 * (wetL - wetR) * p.width;
        wetL = (mid + side) * (p.phaseL ? -1.0 : 1.0) * duckGain;
        wetR = (mid - side) * (p.phaseR ? -1.0 : 1.0) * duckGain;

        const double mix = mixSm.next(), gain = gainSm.next();
        double outL = (inL * (1.0 - mix) + wetL * mix) * gain;
        double outR = (inR * (1.0 - mix) + wetR * mix) * gain;
        outL = util::safetyClip (outL);
        outR = util::safetyClip (outR);
        if (p.mono)
            outL = outR = 0.5 * (outL + outR);

        meters.outPeak[0] = std::max (meters.outPeak[0], std::abs (outL));
        meters.outPeak[1] = std::max (meters.outPeak[1], std::abs (outR));
        left[i] = (float) outL;
        right[i] = (float) outR;
    }
}

// ---------------------------------------------------------------------------------------------- single / ping-pong
void Engine::processStereo (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept
{
    const bool pingPong = p.engine == kPingPong;
    const bool tape = p.character == kTape;
    const double depthSamples = p.modDepthMs * 0.001 * fs;

    advancePhase (modPhase, p.modRate, fs);

    reverseMix = p.reverse ? std::min (1.0, reverseMix + reverseStep) : std::max (0.0, reverseMix - reverseStep);

    double raw[2], wet[2];
    double forward[2]; // what a frozen loop recirculates, so that backwards playback does not change it
    for (size_t c = 0; c < 2; ++c)
    {
        auto& ch = chan[c];
        ch.delaySm = stereoTarget[c] + smoothCoeff * (ch.delaySm - stereoTarget[c]);
        if (std::abs (ch.delaySm - stereoTarget[c]) < 1.0e-6)
            ch.delaySm = stereoTarget[c];

        double mod = depthSamples * std::sin (kTwoPi * (modPhase + 0.25 * (double) c));
        if (tape)
        {
            advancePhase (ch.wowPhase, 0.43 + 0.05 * (double) c, fs);
            advancePhase (ch.flutterPhase, 6.3 + 0.7 * (double) c, fs);
            mod += tapeWobble (ch.wowPhase, ch.flutterPhase, fs);
        }
        raw[c] = forward[c] = ch.line.read (clampDelay (ch.delaySm + mod));
        if (reverseMix > 0.0)
        {
            // the length is the set time, not the glide towards it
            const double back = ch.backwards.process (ch.line, stereoTarget[c], mod);
            raw[c] += reverseMix * (back - raw[c]);
        }
        else
            ch.backwards.reset();
        const double colored = ch.loop.character.process (raw[c], p.character);
        wet[c] = p.freeze ? raw[c] : colored;
    }

    for (size_t c = 0; c < 2; ++c)
    {
        auto& ch = chan[c];
        const size_t src = pingPong ? 1 - c : c;
        const double fb = ch.loop.feedback (wet[src], forward[src], p.feedback, p.freeze);
        double x = pingPong ? (c == 0 ? 0.5 * (inL + inR) : 0.0) : (c == 0 ? inL : inR);
        if (p.freeze)
            x = 0.0;
        ch.line.write (x + fb);
        ch.line.advance();
    }
    wetL = wet[0];
    wetR = wet[1];
}

// ---------------------------------------------------------------------------------------------- multi-tap
void Engine::processMultiTap (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept
{
    const bool tape = p.character == kTape;
    advancePhase (tapModPhase, p.modRate, fs);
    advancePhase (tapePhaseWow, 0.43, fs);
    advancePhase (tapePhaseFlutter, 6.3, fs);
    double mod = p.modDepthMs * 0.001 * fs * std::sin (kTwoPi * tapModPhase);
    if (tape)
        mod += tapeWobble (tapePhaseWow, tapePhaseFlutter, fs);

    double outL = 0.0, outR = 0.0;
    double rawSource = 0.0, wetSource = 0.0;
    for (int t = 0; t <= kNumTaps; ++t)
    {
        auto& ts = tapState[(size_t) t];
        const auto& tp = t < kNumTaps ? p.taps[(size_t) t] : p.fbTap;
        ts.delaySm = tapTarget[(size_t) t] + smoothCoeff * (ts.delaySm - tapTarget[(size_t) t]);
        if (std::abs (ts.delaySm - tapTarget[(size_t) t]) < 1.0e-6)
            ts.delaySm = tapTarget[(size_t) t];

        const double raw = tapLine.read (clampDelay (ts.delaySm + mod));

        if (tp.filter != ts.filterType || tp.freq != ts.filterFreq)
        {
            ts.filterType = tp.filter;
            ts.filterFreq = tp.freq;
            const auto mode = tp.filter == kFilterHp   ? dsp::SvfFilter::Mode::HighPass
                              : tp.filter == kFilterBp ? dsp::SvfFilter::Mode::BandPass
                                                       : dsp::SvfFilter::Mode::LowPass;
            ts.filter.set (mode, tp.freq, tp.filter == kFilterBp ? 1.0 : 0.7071);
        }
        double sig = tp.filter == kFilterOff ? raw : ts.filter.process (raw);
        sig = ts.character.process (sig, p.character);
        if (p.freeze)
            sig = raw;

        const bool audible = t < kNumTaps ? tp.on : tp.gain > 0.0011;
        if (audible)
        {
            double gl, gr;
            util::panGains (tp.pan, gl, gr);
            outL += tp.gain * gl * sig;
            outR += tp.gain * gr * sig;
        }
        if (t == p.fbSource)
        {
            rawSource = raw;
            wetSource = sig;
        }
    }

    const double fb = tapLoop.feedback (wetSource, rawSource, p.feedback, p.freeze);
    const double x = p.freeze ? 0.0 : 0.5 * (inL + inR);
    tapLine.write (x + fb);
    tapLine.advance();
    wetL = outL;
    wetR = outR;
}

// ---------------------------------------------------------------------------------------------- multiband
void Engine::processMultiband (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept
{
    double bandIn[2][dsp::Crossover::kMaxBands];
    crossover[0].process (inL, bandIn[0]);
    crossover[1].process (inR, bandIn[1]);

    const bool tape = p.character == kTape;
    advancePhase (tapePhaseWow, 0.43, fs);
    advancePhase (tapePhaseFlutter, 6.3, fs);
    const double wobble = tape ? tapeWobble (tapePhaseWow, tapePhaseFlutter, fs) : 0.0;

    double outL = 0.0, outR = 0.0;
    for (size_t b = 0; b < (size_t) kNumBands; ++b)
    {
        const auto& bp = p.bands[b];
        bandDelaySm[b] = bandTarget[b] + smoothCoeff * (bandDelaySm[b] - bandTarget[b]);
        if (std::abs (bandDelaySm[b] - bandTarget[b]) < 1.0e-6)
            bandDelaySm[b] = bandTarget[b];

        advancePhase (bandModPhase[b], bp.modRate, fs);
        const double depth = bp.modDepthMs * 0.001 * fs;

        double raw[2], wet[2];
        for (size_t c = 0; c < 2; ++c)
        {
            auto& ch = band[b][c];
            const double mod = depth * std::sin (kTwoPi * (bandModPhase[b] + 0.25 * (double) c)) + wobble;
            raw[c] = ch.line.read (clampDelay (bandDelaySm[b] + mod));
            const double colored = ch.loop.character.process (raw[c], p.character);
            wet[c] = p.freeze ? raw[c] : colored;
        }
        for (size_t c = 0; c < 2; ++c)
        {
            auto& ch = band[b][c];
            const double wetSrc = (1.0 - bp.cross) * wet[c] + bp.cross * wet[1 - c];
            const double rawSrc = (1.0 - bp.cross) * raw[c] + bp.cross * raw[1 - c];
            const double fb = ch.loop.feedback (wetSrc, rawSrc, bp.feedback, p.freeze);
            const double x = p.freeze ? 0.0 : bandIn[c][b];
            ch.line.write (x + fb);
            ch.line.advance();
        }
        if (! bp.mute)
        {
            outL += bp.gain * wet[0];
            outR += bp.gain * wet[1];
        }
    }
    wetL = outL;
    wetR = outR;
}
} // namespace ofx::delay
