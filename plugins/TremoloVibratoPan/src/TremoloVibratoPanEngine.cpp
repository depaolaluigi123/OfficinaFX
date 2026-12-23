#include "TremoloVibratoPanEngine.h"

namespace ofx::tremolovibratopan
{
namespace
{
    dsp::LfoShape toShape (int waveform) noexcept
    {
        switch (waveform)
        {
            case kTriangle: return dsp::LfoShape::Triangle;
            case kSquare: return dsp::LfoShape::Square;
            case kSaw: return dsp::LfoShape::SawUp;
            case kSampleHold: return dsp::LfoShape::SampleHold;
            case kSmoothRandom: return dsp::LfoShape::SmoothRandom;
            default: return dsp::LfoShape::Sine;
        }
    }

    constexpr double kLeakHz = 0.3; ///< the FM delay drifts back to its centre below this rate
} // namespace

void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    smooth = std::exp (-1.0 / (0.03 * fs));
    for (auto& l : line)
        l.prepare ((int) std::ceil (kMaxSeconds * fs) + 8);
    for (auto* l : { &lfoAm, &lfoFm, &lfoPan })
        l->prepare (fs);
    lfoAm.setSeed (101u);
    lfoFm.setSeed (101u);
    lfoPan.setSeed (303u);
    reset();
}

void Engine::reset()
{
    for (auto& l : line)
        l.reset();
    for (auto* l : { &lfoAm, &lfoFm, &lfoPan })
        l->reset();
    fmDelay = kFmCentreSeconds * fs;
    firstBlock = true;
    fmWasOn = false;
}

void Engine::process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                      BlockMeters& meters)
{
    if (firstBlock)
    {
        mixSm = p.mix;
        gainSm = p.gain;
        firstBlock = false;
    }

    const double beats = util::syncBeats (p.sync);
    const double xf = std::clamp (p.xFactor, 0.25, 4.0);
    auto setup = [&] (dsp::Lfo& lfo, double phaseCycles, double rateScale)
    {
        lfo.setShape (toShape (p.waveform));
        lfo.setPhaseOffset (phaseCycles);
        if (beats > 0.0)
        {
            lfo.setTempoSync (tempo.bpm, beats / rateScale);
            if (tempo.playing && tempo.hasPpq)
                lfo.lockToPpq (tempo.ppq, beats / rateScale);
        }
        else
            lfo.setFrequency (p.rate * rateScale);
    };
    setup (lfoAm, p.amPhase, 1.0);
    setup (lfoFm, p.fmPhase, 1.0);
    setup (lfoPan, 0.0, xf);

    const double centre = kFmCentreSeconds * fs;
    const double maxDelay = (double) line[0].getMaxDelay();
    const double leak = 2.0 * dsp::kPi * kLeakHz / fs;
    const int fmLatency = fmLatencySamples (fs);
    const double centsToLn = std::log (2.0) / 1200.0;
    const double mixTarget = p.mix, gainTarget = p.gain;

    for (int i = 0; i < numSamples; ++i)
    {
        double in[2] = { util::finiteOrZero ((double) left[i]), util::finiteOrZero ((double) right[i]) };
        if (p.mono)
            in[0] = in[1] = 0.5 * (in[0] + in[1]);
        meters.inPeak[0] = std::max (meters.inPeak[0], std::abs (in[0]));
        meters.inPeak[1] = std::max (meters.inPeak[1], std::abs (in[1]));

        mixSm = mixTarget + smooth * (mixSm - mixTarget);
        gainSm = gainTarget + smooth * (gainSm - gainTarget);

        const double lAm = lfoAm.next(), lFm = lfoFm.next(), lPan = lfoPan.next();

        // FM path: a delay whose rate of change is 1 - pitch ratio (a leaky integrator keeps it near its centre)
        if (p.fmOn && ! fmWasOn)
            fmDelay = centre;
        fmWasOn = p.fmOn;
        if (p.fmOn)
        {
            const double ratio = std::exp (p.fmCents * lFm * centsToLn);
            fmDelay += (1.0 - ratio) - leak * (fmDelay - centre);
            fmDelay = std::clamp (fmDelay, 4.0, maxDelay - 4.0);
        }

        double wet[2], dry[2];
        for (size_t c = 0; c < 2; ++c)
        {
            const double v = p.fmOn ? line[c].read (fmDelay) : in[c];
            dry[c] = p.fmOn ? line[c].read ((double) fmLatency) : in[c];
            line[c].write (in[c]);
            line[c].advance();
            wet[c] = v;
        }

        if (p.amOn)
        {
            const double g = amGain (p.amDepth, lAm);
            wet[0] *= g;
            wet[1] *= g;
        }
        if (p.panOn && ! p.mono)
        {
            double gl, gr;
            util::panGains (p.panCenter + p.panRange * lPan, gl, gr);
            wet[0] *= gl;
            wet[1] *= gr;
        }

        double out[2];
        for (size_t c = 0; c < 2; ++c)
        {
            double o = util::safetyClip ((dry[c] * (1.0 - mixSm) + wet[c] * mixSm) * gainSm);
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
} // namespace ofx::tremolovibratopan
