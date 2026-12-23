#include "EnvelopeFXEngine.h"

namespace ofx::envelopefx
{
void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    fastRel = std::exp (-1.0 / (0.010 * fs));
    slowRel = std::exp (-1.0 / (0.050 * fs));
    esCoef = std::exp (-1.0 / (0.0005 * fs));
    gCoef = std::exp (-1.0 / (0.0015 * fs));
    delayCoef = std::exp (-1.0 / (0.05 * fs));
    const int sliceMax = (int) std::ceil (kMaxGlitchSliceSeconds * fs) + 8;
    for (int c = 0; c < 2; ++c)
    {
        slice[c].assign ((size_t) sliceMax, 0.0f);
        hp[c].prepare (fs);
        lp[c].prepare (fs);
        dHp[c].prepare (fs);
        dLp[c].prepare (fs);
        dc[c].prepare (fs);
        delay[c].prepare ((int) std::ceil (kMaxDelaySeconds * fs) + 16);
    }
    fadeLen = std::max (1, (int) std::lround (0.0005 * fs));
    reset();
}

void Engine::reset() noexcept
{
    fast = slowSq = 0.0;
    armed = true;
    holdoff = 0;
    running = false;
    runPos = 0.0;
    es = 0.0;
    glitchActive = false;
    glitchPos = 0;
    gMix = 0.0;
    hpActive = lpActive = false;
    delayInit = false;
    for (int c = 0; c < 2; ++c)
    {
        hp[c].reset();
        lp[c].reset();
        dHp[c].reset();
        dLp[c].reset();
        dc[c].reset();
        delay[c].reset();
        std::fill (slice[c].begin(), slice[c].end(), 0.0f);
    }
    envValue.store (0.0f, std::memory_order_relaxed);
    envProgress.store (-1.0f, std::memory_order_relaxed);
}

void Engine::process (const Params& p, const dsp::HostTempo& tempo, float* l, float* r, int n, BlockMeters& m)
{
    const double beats = util::syncBeats (p.sync);
    const double lenMs = std::clamp (beats > 0.0 ? beats * 60000.0 / std::max (20.0, tempo.bpm) : p.envLengthMs, 10.0, 8000.0);
    lenSamples = std::max (1.0, lenMs * 0.001 * fs);

    // transient detector thresholds (from the sensitivity)
    const double s = std::clamp (p.sensitivity, 0.0, 1.0);
    const double onsetRatio = dsp::dbToGain (14.0 - 9.0 * s);   // fast peak over slow RMS: 14 dB .. 5 dB
    const double rearmRatio = dsp::dbToGain (0.5 * (14.0 - 9.0 * s));
    const double floorLin = dsp::dbToGain (-20.0 - 40.0 * s);   // -20 dBFS .. -60 dBFS
    const int holdoffSamples = (int) (0.02 * fs);

    const int sliceSamples = std::clamp ((int) std::lround (Engine::glitchSliceSeconds (lenMs) * fs), 8, (int) slice[0].size());
    const bool filtersLow = p.lowCut > 0.0, filtersHigh = p.highCut > 0.0;
    if (filtersLow && ! hpActive)
        hp[0].reset(), hp[1].reset();
    if (filtersHigh && ! lpActive)
        lp[0].reset(), lp[1].reset();
    hpActive = filtersLow;
    lpActive = filtersHigh;

    // delay settings
    const double delayTarget = std::clamp (p.delayFactor * lenMs * 0.001, 0.002, kMaxDelaySeconds) * fs;
    const double qLow = qFromRes (p.delayLowRes), qHigh = qFromRes (p.delayHighRes);
    const double fbEff = std::clamp (p.delayFeedback, 0.0, 0.95) / std::max (1.0, std::max (qLow, qHigh));
    const bool delayOn = p.delayAmount > 0.0;
    if (! delayOn)
    {
        for (int c = 0; c < 2; ++c)
        {
            delay[c].reset();
            dHp[c].reset();
            dLp[c].reset();
            dc[c].reset();
        }
    }
    else
    {
        for (int c = 0; c < 2; ++c)
        {
            dHp[c].set (dsp::SvfFilter::Mode::HighPass, std::clamp (p.delayLowCut, 10.0, 0.45 * fs), qLow);
            dLp[c].set (dsp::SvfFilter::Mode::LowPass, std::clamp (p.delayHighCut, 100.0, 0.45 * fs), qHigh);
        }
    }
    if (! delayInit)
    {
        delayCur = delayTarget;
        delayInit = true;
    }

    int ctl = 0;
    double fcHp = 20.0, fcLp = 20000.0, qHp = 0.707, qLp = 0.707, bHp = 0.0, bLp = 0.0;
    for (int i = 0; i < n; ++i)
    {
        double x[2] = { util::finiteOrZero (l[i]), util::finiteOrZero (r[i]) };
        if (p.mono)
            x[0] = x[1] = 0.5 * (x[0] + x[1]);
        const double dry[2] = { x[0], x[1] };

        // ---- transient detector
        const double mag = std::max (std::abs (x[0]), std::abs (x[1]));
        const double slowPrev = std::sqrt (slowSq);
        fast = mag > fast ? mag : mag + fastRel * (fast - mag);
        slowSq = mag * mag + slowRel * (slowSq - mag * mag);
        if (holdoff > 0)
            --holdoff;
        if (armed && holdoff == 0 && fast > floorLin && fast > slowPrev * onsetRatio)
        {
            armed = false;
            holdoff = holdoffSamples;
            running = true;
            runPos = 0.0;
            glitchPos = 0;
            rng = rng * 1664525u + 1013904223u;
            glitchActive = p.glitch > 0.0 && (double) (rng >> 8) / 16777216.0 < p.glitch;
            sliceLen = sliceSamples;
            triggerCount.fetch_add (1, std::memory_order_relaxed);
        }
        else if (! armed && fast < slowPrev * rearmRatio)
            armed = true;

        // ---- envelope: 1 at the transient, linear fall to 0 over the envelope length
        double e = 0.0;
        if (running)
        {
            e = std::max (0.0, 1.0 - runPos / lenSamples);
            runPos += 1.0;
            if (runPos >= lenSamples)
            {
                running = false;
                glitchActive = false;
            }
        }
        es = e + esCoef * (es - e);
        if (! running && es < 1.0e-7)
            es = 0.0;

        // ---- stutter: record the first slice after the transient, then repeat it until the envelope ends
        double g[2] = { x[0], x[1] };
        double gTarget = 0.0;
        double loopV[2] = { 0.0, 0.0 };
        if (glitchActive)
        {
            if (glitchPos < sliceLen)
            {
                for (int c = 0; c < 2; ++c)
                    slice[c][(size_t) glitchPos] = (float) x[c];
            }
            else
            {
                const int idx = (glitchPos - sliceLen) % sliceLen;
                double w = 1.0;
                if (idx < fadeLen)
                    w = (idx + 1.0) / fadeLen;
                else if (idx >= sliceLen - fadeLen)
                    w = (sliceLen - idx) / (double) fadeLen;
                for (int c = 0; c < 2; ++c)
                    loopV[c] = slice[c][(size_t) idx] * w;
                gTarget = 1.0;
            }
            ++glitchPos;
        }
        gMix = gTarget + gCoef * (gMix - gTarget);
        if (! glitchActive && gMix < 1.0e-6)
            gMix = 0.0;
        if (gMix > 0.0)
            for (int c = 0; c < 2; ++c)
                g[c] = x[c] * (1.0 - gMix) + loopV[c] * gMix;

        // ---- sweeps (coefficients refreshed every 8 samples)
        if ((ctl++ & 7) == 0)
        {
            const double xl = p.lowCut * es, xh = p.highCut * es;
            fcHp = std::min (20.0 * std::pow (600.0, xl), 0.45 * fs);
            fcLp = std::max (20000.0 * std::pow (1.0 / 200.0, xh), 40.0);
            fcLp = std::min (fcLp, 0.45 * fs);
            qHp = qFromRes (p.lowCutRes);
            qLp = qFromRes (p.highCutRes);
            bHp = std::min (1.0, 20.0 * xl);
            bLp = std::min (1.0, 20.0 * xh);
            for (int c = 0; c < 2; ++c)
            {
                if (hpActive)
                    hp[c].set (dsp::SvfFilter::Mode::HighPass, fcHp, qHp);
                if (lpActive)
                    lp[c].set (dsp::SvfFilter::Mode::LowPass, fcLp, qLp);
            }
        }
        double y[2];
        const double vol = 1.0 + p.volume * es;
        for (int c = 0; c < 2; ++c)
        {
            double v = g[c];
            if (hpActive)
                v = v * (1.0 - bHp) + hp[c].process (v) * bHp;
            if (lpActive)
                v = v * (1.0 - bLp) + lp[c].process (v) * bLp;
            y[c] = v * vol;
        }

        // ---- envelope-driven delay: its length follows the envelope length, the send follows the envelope
        double wet[2] = { y[0], y[1] };
        if (delayOn)
        {
            delayCur = delayTarget + delayCoef * (delayCur - delayTarget);
            const double d = std::max (2.0, delayCur);
            for (int c = 0; c < 2; ++c)
            {
                const double echo = delay[c].read (d - 1.0);
                double fb = dc[c].process (dLp[c].process (dHp[c].process (echo)));
                fb = util::softLimit (fb * fbEff);
                delay[c].write (util::finiteOrZero (y[c] * p.delayAmount * es + fb));
                delay[c].advance();
                wet[c] += echo;
            }
        }

        double out[2];
        for (int c = 0; c < 2; ++c)
        {
            out[c] = util::safetyClip (util::finiteOrZero (dry[c] * (1.0 - p.mix) + wet[c] * p.mix));
            m.outPeak[c] = std::max (m.outPeak[c], std::abs (out[c]));
        }
        l[i] = (float) out[0];
        r[i] = (float) out[1];
    }
    envValue.store ((float) es, std::memory_order_relaxed);
    envProgress.store (running ? (float) (runPos / lenSamples) : -1.0f, std::memory_order_relaxed);
}
} // namespace ofx::envelopefx
