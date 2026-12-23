#include "ChorusEngine.h"

namespace ofx::chorus
{
namespace
{
    constexpr double kGlideMs = 100.0;  // delay, depth, rate, width, voice offsets
    constexpr double kFastMs = 20.0;    // mix, gain, filters, voice gains
    constexpr double kModeFadeMs = 15.0;
    constexpr double kOutLimit = 32.0;
}

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    const int maxDelay = (int) std::ceil (0.040 * fs) + 16;
    for (auto& c : chan)
        c.line.prepare (maxDelay);
    for (auto* s : { &sDelay, &sDepth, &sRate, &sWidth })
        s->prepare (fs, kGlideMs);
    for (auto* s : { &sLowCut, &sTone, &sMix, &sGain })
        s->prepare (fs, kFastMs);
    for (int k = 0; k < kMaxVoices; ++k)
    {
        sVoiceGain[k].prepare (fs, kFastMs);
        sVoiceOffset[k].prepare (fs, kGlideMs);
    }
    fadeStep = 1.0 / std::max (1.0, kModeFadeMs * 0.001 * fs);
    reset();
}

void Engine::clearHistory() noexcept
{
    for (auto& c : chan)
    {
        c.line.reset();
        c.hp.reset();
        c.lp = 0.0;
    }
}

void Engine::reset() noexcept
{
    clearHistory();
    phase = fastPhase = 0.0;
    wetFade = 1.0;
    first = true;
    wasMono = false;
    tick = 0;
    usedLowCut = usedTone = -1.0;
}

void Engine::applyModeTargets (const Params& p, bool snap) noexcept
{
    const bool ens = modeCur == 1;
    const int n = std::clamp (p.voices, 1, kMaxVoices);
    for (int k = 0; k < kMaxVoices; ++k)
    {
        const double g = ens ? (k < kEnsembleTaps ? 1.0 : 0.0) : (k < n ? 1.0 : 0.0);
        const double off = ens ? (double) k / kEnsembleTaps : (double) k / n;
        if (snap)
        {
            sVoiceGain[k].setCurrent (g);
            sVoiceOffset[k].setCurrent (off);
        }
        else
        {
            sVoiceGain[k].setTarget (g);
            sVoiceOffset[k].setTarget (off);
        }
    }
}

void Engine::snapTo (const Params& p) noexcept
{
    modeCur = p.mode;
    sDelay.setCurrent (p.delayMs);
    sDepth.setCurrent (p.depth);
    sRate.setCurrent (p.rate);
    sWidth.setCurrent (p.width);
    sLowCut.setCurrent (p.lowCutHz);
    sTone.setCurrent (p.toneHz);
    sMix.setCurrent (p.mix);
    sGain.setCurrent (p.outGain);
    applyModeTargets (p, true);
    wetFade = 1.0;
    updateFilters (true);
}

void Engine::updateFilters (bool force) noexcept
{
    const double lc = sLowCut.getCurrent(), tn = sTone.getCurrent();
    if (force || lc != usedLowCut)
    {
        usedLowCut = lc;
        const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, lc, 0.7071067811865476);
        chan[0].hp.setCoeffs (c);
        chan[1].hp.setCoeffs (c);
    }
    if (force || tn != usedTone)
    {
        usedTone = tn;
        const double fc = std::min (tn, 0.45 * fs);
        lpCoef = 1.0 - std::exp (-dsp::kTwoPi * fc / fs);
    }
}

void Engine::process (const Params& p, float* left, float* right, int n, BlockMeters& meters) noexcept
{
    if (first)
    {
        snapTo (p);
        first = false;
    }
    if (p.mono != wasMono)
    {
        if (! p.mono)
        {
            chan[1].line.reset();
            chan[1].hp.reset();
            chan[1].lp = 0.0;
        }
        wasMono = p.mono;
    }

    const int nCh = p.mono ? 1 : 2;
    const double invFs = 1.0 / fs;

    // targets that do not depend on the mode fade
    sDelay.setTarget (p.delayMs);
    sDepth.setTarget (p.depth);
    sRate.setTarget (p.rate);
    sWidth.setTarget (p.width);
    sLowCut.setTarget (p.lowCutHz);
    sTone.setTarget (p.toneHz);
    sMix.setTarget (p.mix);
    sGain.setTarget (p.outGain);

    bool bad = false;
    for (int i = 0; i < n; ++i)
    {
        // mode switch: fade the wet signal out, change, fade back in
        if (modeCur != p.mode)
        {
            wetFade -= fadeStep;
            if (wetFade <= 0.0)
            {
                wetFade = 0.0;
                modeCur = p.mode;
                applyModeTargets (p, true);
            }
        }
        else
        {
            if (wetFade < 1.0)
                wetFade = std::min (1.0, wetFade + fadeStep);
            applyModeTargets (p, false);
        }

        const double delayMs = sDelay.next(), depth = sDepth.next(), rate = sRate.next(), width = sWidth.next();
        sLowCut.next();
        sTone.next();
        const double mix = sMix.next(), gain = sGain.next();
        double vg[kMaxVoices], vo[kMaxVoices];
        double nEff = 0.0;
        for (int k = 0; k < kMaxVoices; ++k)
        {
            vg[k] = sVoiceGain[k].next();
            vo[k] = sVoiceOffset[k].next();
            nEff += vg[k];
        }
        nEff = std::max (1.0, nEff);

        if (tick == 0)
            updateFilters (false);
        tick = (tick + 1) % kTick;

        // input
        double in[2];
        in[0] = (double) left[i];
        in[1] = (double) right[i];
        if (! std::isfinite (in[0]))
            in[0] = 0.0;
        if (! std::isfinite (in[1]))
            in[1] = 0.0;
        meters.inPeak[0] = std::max (meters.inPeak[0], std::abs (in[0]));
        meters.inPeak[1] = std::max (meters.inPeak[1], std::abs (in[1]));
        if (p.mono)
            in[0] = in[1] = 0.5 * (in[0] + in[1]);

        const bool ens = modeCur == 1;
        const double ampMs = modulationMs (depth, delayMs, rate);
        const double norm = 1.0 / std::sqrt (nEff);
        const double halfSpan = std::max (0.5 * (nEff - 1.0), 0.5);

        for (int c = 0; c < nCh; ++c)
            chan[c].line.write (in[c]);

        double wet[2] = { 0.0, 0.0 };
        for (int k = 0; k < kMaxVoices; ++k)
        {
            if (vg[k] <= 0.0)
                continue;
            const double pan = std::clamp ((k - 0.5 * (nEff - 1.0)) / halfSpan, -1.0, 1.0) * width;
            for (int c = 0; c < nCh; ++c)
            {
                double m;
                if (ens)
                {
                    const double rot = c == 1 ? kEnsembleRotation * width : 0.0;
                    const double ps = phase + vo[k] + rot, pf = fastPhase + vo[k] + rot;
                    m = (std::sin (dsp::kTwoPi * ps) + kEnsembleFastWeight * std::sin (dsp::kTwoPi * pf))
                        / (1.0 + kEnsembleFastWeight);
                }
                else
                {
                    const double off = c == 1 ? kRightPhaseOffset * width : 0.0;
                    m = std::sin (dsp::kTwoPi * (phase + vo[k] + off));
                }
                const double d = (delayMs + ampMs * m) * 0.001 * fs;
                const double tap = chan[c].line.read (d);
                const double g = p.mono ? 1.0 : panGainLeft (c == 0 ? pan : -pan);
                wet[c] += vg[k] * g * tap;
            }
        }
        for (int c = 0; c < nCh; ++c)
            chan[c].line.advance();

        // slow phases
        phase += rate * invFs;
        phase -= std::floor (phase);
        fastPhase += std::min (kEnsembleFastRatio * rate, kEnsembleFastMaxHz) * invFs;
        fastPhase -= std::floor (fastPhase);

        const double dryG = std::cos (mix * dsp::kPi * 0.5), wetG = std::sin (mix * dsp::kPi * 0.5) * wetFade * norm;
        double out[2];
        for (int c = 0; c < nCh; ++c)
        {
            double w = chan[c].hp.process (wet[c]);
            chan[c].lp += lpCoef * (w - chan[c].lp);
            w = chan[c].lp;
            if (! std::isfinite (w))
            {
                bad = true;
                w = 0.0;
            }
            out[c] = (dryG * in[c] + wetG * w) * gain;
        }
        if (p.mono)
            out[1] = out[0];
        for (int c = 0; c < 2; ++c)
        {
            out[c] = std::clamp (out[c], -kOutLimit, kOutLimit);
            meters.outPeak[c] = std::max (meters.outPeak[c], std::abs (out[c]));
        }
        left[i] = (float) out[0];
        right[i] = (float) out[1];
    }
    meters.phase = phase;
    if (bad)
    {
        reset();
        for (int i = 0; i < n; ++i)
            left[i] = right[i] = 0.0f;
    }
}
} // namespace ofx::chorus
