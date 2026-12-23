#include "ADTSimEngine.h"

namespace ofx::adtsim
{
namespace
{
    constexpr double kTwoPi = dsp::kTwoPi;

    dsp::LfoShape toLfoShape (int choice) noexcept
    {
        switch (choice)
        {
            case kShapeTriangle: return dsp::LfoShape::Triangle;
            case kShapeSmooth: return dsp::LfoShape::SmoothRandom;
            case kShapeSampleHold: return dsp::LfoShape::SampleHold;
            default: return dsp::LfoShape::Sine;
        }
    }

    inline double drive (double x, double driveDb) noexcept
    {
        if (driveDb < 0.05)
            return x;
        const double g = dsp::dbToGain (driveDb);
        return std::tanh (g * x) / g;
    }
} // namespace

// ------------------------------------------------------------------------------------------------ Voice
void Voice::prepare (double sampleRate)
{
    fs = sampleRate;
    smooth = std::exp (-1.0 / (0.03 * fs));
    for (auto& l : line)
        l.prepare ((int) std::ceil (kMaxSeconds * fs) + 8);
    for (auto& d : dc)
        d.prepare (fs);
    reset();
}

void Voice::reset() noexcept
{
    for (auto& l : line)
        l.reset();
    for (auto& d : dc)
        d.reset();
    fbPrev = { 0.0, 0.0 };
    sweep = modPhase = 0.0;
    active = false;
}

void Voice::process (const VoiceParams& p, double inL, double inR, double& outL, double& outR) noexcept
{
    const double target = std::clamp (p.delayMs, 0.0, 60.0) * 0.001 * fs;
    if (! active)
    {
        reset();
        dSm = target;
        grainSm = 0.012 * fs;
        active = true;
    }
    dSm = target + smooth * (dSm - target);
    if (std::abs (dSm - target) < 1.0e-6)
        dSm = target;

    modPhase += p.rate / fs;
    modPhase -= std::floor (modPhase);
    const double modDepth = p.depth * 0.003 * fs;

    const double in[2] = { inL, inR };
    for (size_t c = 0; c < 2; ++c)
        line[c].write (in[c] + fbPrev[c]);

    const double octaves = (double) (p.octave - kOctaveSame) + p.detuneCents / 1200.0;
    const double maxDelay = (double) line[0].getMaxDelay();
    double y[2];
    if (std::abs (octaves) < 1.0e-9)
    {
        for (size_t c = 0; c < 2; ++c)
        {
            const double mod = modDepth * std::sin (kTwoPi * (modPhase + 0.25 * (double) c));
            y[c] = line[c].read (std::clamp (dSm + mod, 0.0, maxDelay));
        }
    }
    else
    {
        const double ratio = std::pow (2.0, octaves);
        const double grainTarget = std::clamp (2.0 * dSm, 0.003 * fs, 0.024 * fs);
        grainSm = grainTarget + smooth * (grainSm - grainTarget);
        const double centre = std::max (dSm, 0.5 * grainSm + modDepth);
        sweep += (1.0 - ratio) / grainSm;
        sweep -= std::floor (sweep);
        double sweep2 = sweep + 0.5;
        sweep2 -= std::floor (sweep2);
        const double s = std::sin (dsp::kPi * sweep);
        const double w1 = s * s, w2 = 1.0 - w1;
        for (size_t c = 0; c < 2; ++c)
        {
            const double mod = modDepth * std::sin (kTwoPi * (modPhase + 0.25 * (double) c));
            const double base = centre + mod;
            y[c] = w1 * line[c].read (std::clamp (base + grainSm * (sweep - 0.5), 0.0, maxDelay))
                   + w2 * line[c].read (std::clamp (base + grainSm * (sweep2 - 0.5), 0.0, maxDelay));
        }
    }

    for (size_t c = 0; c < 2; ++c)
    {
        fbPrev[c] = p.feedback > 0.0 ? util::softLimit (dc[c].process (y[c] * p.feedback)) : 0.0;
        line[c].advance();
    }
    outL = y[0];
    outR = y[1];
}

// ------------------------------------------------------------------------------------------------ Engine
void Engine::prepare (double sampleRate)
{
    fs = sampleRate;
    smooth = std::exp (-1.0 / (0.03 * fs));
    for (auto& v : voices)
        v.prepare (fs);
    for (auto& ch : shelves)
        for (auto& f : ch)
            f.prepare (fs);
    adtMaxSamples = (int) std::lround (kAdtMaxSeconds * fs);
    for (auto& l : alignLine)
        l.prepare ((int) std::ceil (0.07 * fs));
    for (auto& l : adtLine)
        l.prepare (adtMaxSamples + 8);
    lfo.prepare (fs);
    flutterLfo.prepare (fs);
    flutterLfo.setShape (dsp::LfoShape::Sine);
    reset();
}

void Engine::reset() noexcept
{
    for (auto& v : voices)
        v.reset();
    for (auto& ch : shelves)
        for (auto& f : ch)
            f.reset();
    for (auto& l : alignLine)
        l.reset();
    for (auto& l : adtLine)
        l.reset();
    lfo.reset();
    flutterLfo.reset();
    lowLast = highLast = 1.0e9;
    firstBlock = true;
}

void Engine::process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                      BlockMeters& meters)
{
    if (p.eqLowDb != lowLast)
    {
        lowLast = p.eqLowDb;
        for (auto& ch : shelves)
            ch[0].set (dsp::SvfFilter::Mode::LowShelf, 250.0, 0.7071, p.eqLowDb);
    }
    if (p.eqHighDb != highLast)
    {
        highLast = p.eqHighDb;
        for (auto& ch : shelves)
            ch[1].set (dsp::SvfFilter::Mode::HighShelf, 5000.0, 0.7071, p.eqHighDb);
    }

    // block-rate targets
    double delaySum = 0.0;
    int active = 0;
    for (const auto& v : p.voices)
        if (v.on)
        {
            delaySum += v.delayMs;
            ++active;
        }
    alignTarget = active > 0 ? delaySum / active * 0.001 * fs : 0.0;
    copyBaseTarget = p.adtTimeMs * (1.0 + p.varispeed) * 0.001 * fs;
    if (firstBlock)
    {
        alignSm = alignTarget;
        copyBaseSm = copyBaseTarget;
        firstBlock = false;
    }

    if (p.mode != kVoices)
        for (auto& v : voices)
            v.deactivate();

    lfo.setShape (toLfoShape (p.lfoShape));
    const double beats = util::syncBeats (p.lfoSync);
    if (beats > 0.0)
    {
        lfo.setTempoSync (tempo.bpm, beats);
        if (tempo.playing && tempo.hasPpq)
            lfo.lockToPpq (tempo.ppq, beats);
    }
    else
        lfo.setFrequency (p.lfoRate);
    flutterLfo.setFrequency (p.flutterRate);

    for (int i = 0; i < numSamples; ++i)
    {
        double inL = util::finiteOrZero ((double) left[i]);
        double inR = util::finiteOrZero ((double) right[i]);
        if (p.mono)
            inL = inR = 0.5 * (inL + inR);
        meters.inPeak[0] = std::max (meters.inPeak[0], std::abs (inL));
        meters.inPeak[1] = std::max (meters.inPeak[1], std::abs (inR));

        double outL = 0.0, outR = 0.0;
        if (p.mode == kTapeDouble)
            processAdt (p, inL, inR, outL, outR);
        else
            processVoices (p, inL, inR, outL, outR);

        if (! std::isfinite (outL) || ! std::isfinite (outR))
        {
            reset();
            outL = outR = 0.0;
        }
        outL = util::safetyClip (outL * p.outGain);
        outR = util::safetyClip (outR * p.outGain);
        if (p.mono)
            outL = outR = 0.5 * (outL + outR);
        meters.outPeak[0] = std::max (meters.outPeak[0], std::abs (outL));
        meters.outPeak[1] = std::max (meters.outPeak[1], std::abs (outR));
        left[i] = (float) outL;
        right[i] = (float) outR;
    }
}

void Engine::processVoices (const Params& p, double inL, double inR, double& outL, double& outR) noexcept
{
    double sumL = 0.0, sumR = 0.0;
    for (size_t v = 0; v < voices.size(); ++v)
    {
        const auto& vp = p.voices[v];
        if (! vp.on)
        {
            voices[v].deactivate();
            continue;
        }
        double yL, yR, gl, gr;
        voices[v].process (vp, inL, inR, yL, yR);
        util::panGains (vp.pan, gl, gr);
        sumL += vp.gain * gl * yL;
        sumR += vp.gain * gr * yR;
    }
    if (std::abs (p.eqLowDb) > 0.05)
    {
        sumL = shelves[0][0].process (sumL);
        sumR = shelves[1][0].process (sumR);
    }
    if (std::abs (p.eqHighDb) > 0.05)
    {
        sumL = shelves[0][1].process (sumL);
        sumR = shelves[1][1].process (sumR);
    }

    alignSm = alignTarget + smooth * (alignSm - alignTarget);
    if (std::abs (alignSm - alignTarget) < 1.0e-6)
        alignSm = alignTarget;
    const double in[2] = { inL, inR };
    double direct[2];
    for (size_t c = 0; c < 2; ++c)
    {
        alignLine[c].write (in[c]);
        direct[c] = p.alignDirect ? alignLine[c].read (alignSm) : in[c];
        alignLine[c].advance();
    }
    if (p.directOn)
    {
        double gl, gr;
        util::panGains (p.directPan, gl, gr);
        sumL += p.directGain * gl * direct[0];
        sumR += p.directGain * gr * direct[1];
    }
    outL = sumL;
    outR = sumR;
}

void Engine::processAdt (const Params& p, double inL, double inR, double& outL, double& outR) noexcept
{
    copyBaseSm = copyBaseTarget + smooth * (copyBaseSm - copyBaseTarget);
    if (std::abs (copyBaseSm - copyBaseTarget) < 1.0e-6)
        copyBaseSm = copyBaseTarget;

    const double wow = lfo.next();
    const double flutter = flutterLfo.next();
    const double mod = (p.lfoOn ? p.lfoRangeMs * 0.001 * fs * wow : 0.0) + p.flutter * 0.00012 * fs * flutter;
    const double dCopy = std::clamp (copyBaseSm + mod, 0.0, (double) adtMaxSamples - 1.0);

    const double in[2] = { inL, inR };
    double src[2], cpy[2];
    for (size_t c = 0; c < 2; ++c)
    {
        adtLine[c].write (in[c]);
        cpy[c] = adtLine[c].read (dCopy);
        src[c] = p.position == kInFront ? adtLine[c].read ((double) adtMaxSamples) : in[c];
        adtLine[c].advance();
    }

    auto path = [] (const PathParams& pp, const double* s, double& l, double& r)
    {
        if (pp.mute)
            return;
        double gl, gr;
        util::panGains (pp.pan, gl, gr);
        const double k = pp.level * (pp.phase ? -1.0 : 1.0);
        l += gl * k * drive (s[0], pp.driveDb);
        r += gr * k * drive (s[1], pp.driveDb);
    };
    outL = outR = 0.0;
    path (p.src, src, outL, outR);
    path (p.cpy, cpy, outL, outR);
}
} // namespace ofx::adtsim
