#include "MovingSoundSourceEngine.h"

namespace ofx::movingsoundsource
{
void Engine::prepare (double sampleRate, bool padNow)
{
    fs = sampleRate;
    const int maxDelay = (int) std::ceil (kMaxSeconds * fs) + 16;
    delay[0].prepare (maxDelay);
    delay[1].prepare (maxDelay);
    fdn.prepare (fs, 8, 1.0);
    fdn.setSize (0.6);
    fdn.setCrossovers (300.0, 4000.0);
    fdn.setModulation (1.5, 0.35);
    smoothCoef = std::exp (-1.0 / (0.005 * fs));
    reset();
    lastPad = padNow; // a pad that is already on when the plugin loads does not fire
}

void Engine::reset() noexcept
{
    delay[0].reset();
    delay[1].reset();
    fdn.reset();
    for (auto& a : lp1)
        a[0] = a[1] = 0.0;
    isRunning = hasRun = false;
    runPos = 0.0;
    lastPlaying = false;
    armed = true;
    levelEnv = 0.0;
    delayInit = false;
    lastRt = lastBright = -1.0;
    fdnWasOn = false;
    running.store (false, std::memory_order_relaxed);
}

void Engine::startRun() noexcept
{
    isRunning = true;
    hasRun = true;
    runPos = 0.0;
    runCount.fetch_add (1, std::memory_order_relaxed);
}

/** Path parameter u (0 = start point, 1 = end point) of the source at the current sample; advances the run. */
double Engine::positionU (const Params& p) noexcept
{
    const bool pingPong = p.direction == kPingPong;
    const auto idleU = [&] { return hasRun ? finalU : (p.direction == kReverse ? 1.0 : 0.0); };
    if (! isRunning)
        return idleU();

    double tau, u;
    bool rev;
    const double t = runPos / legLen;
    if (pingPong)
    {
        const bool second = t >= 1.0;
        tau = second ? t - 1.0 : t;
        rev = second;
    }
    else
    {
        tau = t;
        rev = p.direction == kReverse;
    }
    tau = std::clamp (tau, 0.0, 1.0);
    // Piecewise-linear time warp so that the closest point is reached at tau == centre.
    const double ucEff = rev ? 1.0 - uc : uc;
    const double w = tau < centre ? ucEff * tau / centre : ucEff + (1.0 - ucEff) * (tau - centre) / (1.0 - centre);
    u = rev ? 1.0 - w : w;

    runPos += 1.0;
    if (runPos >= legLen * (pingPong ? 2.0 : 1.0))
    {
        isRunning = false;
        finalU = pingPong ? 0.0 : (p.direction == kReverse ? 0.0 : 1.0);
    }
    return u;
}

void Engine::process (const Params& p, const dsp::HostTempo& tempo, float* l, float* r, int n, BlockMeters& m)
{
    cur = p;
    const double beats = util::syncBeats (p.sync);
    const double trackSec = beats > 0.0 ? beats * 60.0 / std::max (20.0, tempo.bpm) : p.trackTime;
    legLen = std::max (1.0, trackSec * fs);
    centre = std::clamp (p.centerPct * 0.01, 0.001, 0.999);
    uc = p.path.closestU();

    // Block-level triggers.
    if (p.pad != lastPad)
    {
        lastPad = p.pad;
        if (p.trigger == kManual)
            startRun();
    }
    if (p.trigger == kHostPlay)
    {
        if (tempo.playing && ! lastPlaying)
            startRun();
    }
    lastPlaying = tempo.playing;

    const double thr = dsp::dbToGain (p.trigThresholdDb);
    const double levelRel = std::exp (-1.0 / (0.05 * fs));
    const double rt = std::clamp (p.reverbTime, 0.1, 10.0);
    if (rt != lastRt || p.reverbBright != lastBright)
    {
        const double hi = rt * (0.15 + 0.85 * std::clamp (p.reverbBright, 0.0, 1.0));
        fdn.setDecay (rt, rt, hi);
        lastRt = rt;
        lastBright = p.reverbBright;
    }
    const bool reverbOn = p.reverbAmt > 1.0e-4;
    if (reverbOn && ! fdnWasOn)
        fdn.reset();
    fdnWasOn = reverbOn;

    double lastX = 0.0, lastY = 0.0;
    for (int i = 0; i < n; ++i)
    {
        double inL = util::finiteOrZero (l[i]), inR = util::finiteOrZero (r[i]);
        if (p.mono)
            inL = inR = 0.5 * (inL + inR);

        const double mag = std::max (std::abs (inL), std::abs (inR));
        levelEnv = mag > levelEnv ? mag : mag + levelRel * (levelEnv - mag);
        if (p.trigger == kInputLevel)
        {
            if (levelEnv > thr && armed && ! isRunning)
            {
                startRun();
                armed = false;
            }
            else if (levelEnv < 0.5 * thr)
                armed = true;
        }

        const double u = positionU (p);
        double x, y;
        p.path.at (u, x, y);
        lastX = x;
        lastY = y;
        const double rw = std::sqrt (x * x + y * y);
        const double rm = rw * p.scaleMetres;

        // Motion pitch shift: the propagation delay follows the distance, so the pitch ratio is 1 - d(delay)/dt.
        const double target = 2.0 + p.pitchAmt * rm / kSpeedOfSound * fs;
        const bool firstSample = ! delayInit;
        if (firstSample)
        {
            delayNow = target;
            delayInit = true;
        }
        delayNow += std::clamp (target - delayNow, -0.9, 0.9); // slew limit: pitch factor stays in 0.1 .. 1.9
        const double d = std::min (delayNow, kMaxSeconds * fs);

        const double gTarget = std::pow (std::min (1.0, 0.25 / std::max (rw, 1.0e-3)), p.gainAmt);
        const double panTarget = p.panAmt * std::clamp (x / std::max (rw, 0.05), -1.0, 1.0);
        if (firstSample)
        {
            gainSm = gTarget; // first sample after prepare: start on the parked position, no ramp from unity
            panSm = panTarget;
        }
        gainSm = gTarget + smoothCoef * (gainSm - gTarget);
        panSm = panTarget + smoothCoef * (panSm - panTarget);

        double dry[2] = { delay[0].process (inL, d), delay[1].process (inR, d) };

        // Air absorption: two cascaded one-pole low-passes whose corner falls with distance.
        const double fc = std::clamp (18000.0 * std::exp (-p.airAmt * rm / 60.0), 600.0, 0.45 * fs);
        const double a = std::exp (-dsp::kTwoPi * fc / fs);
        for (int c = 0; c < 2; ++c)
        {
            lp1[c][0] = dsp::flushTiny (a * lp1[c][0] + (1.0 - a) * dry[c]);
            lp1[c][1] = dsp::flushTiny (a * lp1[c][1] + (1.0 - a) * lp1[c][0]);
            dry[c] = lp1[c][1];
        }
        double gl, gr;
        util::panGains (panSm, gl, gr);
        double outL = dry[0] * gainSm * gl, outR = dry[1] * gainSm * gr;

        if (reverbOn)
        {
            double wl, wr;
            fdn.process (inL, inR, wl, wr);
            const double send = p.reverbAmt * 2.0 * rw / (rw + 0.5);
            outL += wl * send;
            outR += wr * send;
        }

        outL *= p.outGain;
        outR *= p.outGain;
        if (p.mono)
            outL = outR = 0.5 * (outL + outR);
        outL = util::safetyClip (util::finiteOrZero (outL));
        outR = util::safetyClip (util::finiteOrZero (outR));
        l[i] = (float) outL;
        r[i] = (float) outR;
        m.outPeak[0] = std::max (m.outPeak[0], std::abs (outL));
        m.outPeak[1] = std::max (m.outPeak[1], std::abs (outR));
    }
    dotX.store ((float) lastX, std::memory_order_relaxed);
    dotY.store ((float) lastY, std::memory_order_relaxed);
    running.store (isRunning, std::memory_order_relaxed);
}
} // namespace ofx::movingsoundsource
