#include "FlangerEngine.h"

namespace ofx::flanger
{
namespace
{
    dsp::LfoShape toShape (int waveform) noexcept
    {
        switch (waveform)
        {
            case kTriangle:
            case kExp: return dsp::LfoShape::Triangle;
            case kRandom: return dsp::LfoShape::SmoothRandom;
            default: return dsp::LfoShape::Sine;
        }
    }
} // namespace

double Engine::sweepFactor (int waveform, double w, double depth) noexcept
{
    if (waveform == kExp)
        return std::pow (2.0, 1.5 * depth * w);
    return 1.0 + depth * w;
}

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    smooth = std::exp (-1.0 / (0.03 * fs));
    for (size_t c = 0; c < 2; ++c)
    {
        chan[c].line.prepare ((int) std::ceil (kMaxSeconds * fs) + 8);
        chan[c].lfo.prepare (fs);
        chan[c].lfo.setSeed (c == 0 ? 12345u : 777u);
        chan[c].filter.prepare (fs);
        chan[c].dc.prepare (fs);
    }
    reset();
}

void Engine::reset()
{
    for (auto& c : chan)
    {
        c.line.reset();
        c.filter.reset();
        c.dc.reset();
        c.fbPrev = c.held = 0.0;
        c.lfo.reset();
    }
    filterLast = -1.0;
    filterTypeLast = -1;
    firstBlock = true;
}

void Engine::process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                      BlockMeters& meters)
{
    const double centreTarget = p.delayMs * 0.001 * fs;
    const double maxDelay = (double) chan[0].line.getMaxDelay();
    if (firstBlock)
    {
        for (auto& c : chan)
            c.delaySm = centreTarget;
        mixSm = p.mix;
        gainSm = p.gain;
        firstBlock = false;
    }

    if (p.filterOn && (p.filterFreq != filterLast || p.filterType != filterTypeLast))
    {
        filterLast = p.filterFreq;
        filterTypeLast = p.filterType;
        for (auto& c : chan)
            c.filter.set (p.filterType == kHighPass ? dsp::SvfFilter::Mode::HighPass : dsp::SvfFilter::Mode::LowPass,
                          p.filterFreq, 0.7071);
    }

    const double beats = util::syncBeats (p.sync);
    double depth[2] = { p.depth, p.independent ? p.depthR : p.depth };
    double feedback[2] = { p.feedback, p.independent ? p.feedbackR : p.feedback };
    for (size_t c = 0; c < 2; ++c)
    {
        auto& lfo = chan[c].lfo;
        lfo.setShape (toShape (p.waveform));
        lfo.setPhaseOffset (c == 1 && ! p.independent ? p.stereoDegrees / 360.0 : 0.0);
        if (beats > 0.0)
        {
            lfo.setTempoSync (tempo.bpm, beats);
            if (tempo.playing && tempo.hasPpq && ! p.stop)
                lfo.lockToPpq (tempo.ppq, beats);
        }
        else
            lfo.setFrequency (c == 1 && p.independent ? p.rateR : p.rate);
    }

    const double mixTarget = p.mix, gainTarget = p.gain;
    const double sign = p.invertMix ? -1.0 : 1.0;
    for (int i = 0; i < numSamples; ++i)
    {
        double in[2] = { util::finiteOrZero ((double) left[i]), util::finiteOrZero ((double) right[i]) };
        if (p.mono)
            in[0] = in[1] = 0.5 * (in[0] + in[1]);
        meters.inPeak[0] = std::max (meters.inPeak[0], std::abs (in[0]));
        meters.inPeak[1] = std::max (meters.inPeak[1], std::abs (in[1]));

        mixSm = mixTarget + smooth * (mixSm - mixTarget);
        gainSm = gainTarget + smooth * (gainSm - gainTarget);

        double out[2];
        for (size_t c = 0; c < 2; ++c)
        {
            auto& ch = chan[c];
            if (! p.stop)
                ch.held = ch.lfo.next();
            ch.delaySm = centreTarget + smooth * (ch.delaySm - centreTarget);
            if (std::abs (ch.delaySm - centreTarget) < 1.0e-6)
                ch.delaySm = centreTarget;

            const double d = std::clamp (ch.delaySm * sweepFactor (p.waveform, ch.held, depth[c]), 1.0, maxDelay);
            // Read before writing: the loop delay is then exactly d samples (no extra sample of lag).
            const double wet = ch.line.read (d);
            const double dry = p.tapeMode ? ch.line.read (std::clamp (ch.delaySm, 1.0, maxDelay)) : in[c];

            double fbSignal = wet;
            if (p.filterOn)
                fbSignal = ch.filter.process (fbSignal);
            const double fbValue = util::softLimit (ch.dc.process (fbSignal * feedback[c]));
            ch.line.write (in[c] + fbValue);
            ch.line.advance();

            double o = dry * (1.0 - mixSm) + sign * wet * mixSm;
            o = util::safetyClip (o * gainSm);
            if (! std::isfinite (o))
            {
                reset();
                o = 0.0;
            }
            out[c] = o;
        }
        if (p.mono)
            out[0] = out[1] = 0.5 * (out[0] + out[1]);
        meters.outPeak[0] = std::max (meters.outPeak[0], std::abs (out[0]));
        meters.outPeak[1] = std::max (meters.outPeak[1], std::abs (out[1]));
        left[i] = (float) out[0];
        right[i] = (float) out[1];
    }
}
} // namespace ofx::flanger