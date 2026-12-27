// Officina Shimmer - engine: pre delay -> diffuser -> feedback delay network; the network's sum goes through two pitch
// shifters and back into it. No allocation after prepare(), no latency of the direct sound.
#pragma once

#include <ofx/dsp/Diffuser.h>
#include <ofx/dsp/Fdn.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/PitchShifter.h>
#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>

#include <algorithm>
#include <cmath>

namespace ofx::shimmer
{
struct Params
{
    double pitch[2] { 12.0, 7.0 }; ///< semitones, fine included
    double level[2] { 1.0, 0.0 };
    double amount = 0.4, buildSeconds = 0.0, decay = 2.7, size = 1.2, preSeconds = 0.0, diffusion = 0.0, dampLow = 0.0,
           dampHigh = 0.5, modDepth = 0.5, modRate = 0.7, tone = 0.5, duck = 0.0, width = 1.0, mix = 0.3;
    bool freeze = false, mono = false;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fdn.prepare (fs, 8, 2.0);
        fdn.setCrossovers (250.0, 4000.0);
        for (auto& s : shifter)
            s.prepare (fs, dsp::PitchShifter::Mode::PhaseVocoder, fs > 50000.0 ? 13 : 12); // long frames: smoother
        for (auto& d : diffuser)
        {
            d.prepare (fs, 6, 1.0);
            d.setGain (0.65);
        }
        for (auto& d : pre)
            d.prepare ((int) (2.0 * fs) + 8);
        buildLine.prepare ((int) (1.0 * fs) + 8);
        for (auto* f : { &lp, &hp })
            f->prepare (fs);
        for (auto* p : { &amount, &level[0], &level[1], &diffusion, &duck, &width, &mix })
            p->prepare (fs, 20.0);
        preTime.prepare (fs, 150.0);
        buildTime.prepare (fs, 150.0);
        duckUp = 1.0 - std::exp (-1.0 / (0.005 * fs));
        duckDown = 1.0 - std::exp (-1.0 / (0.3 * fs));
        wetCoef = 1.0 - std::exp (-1.0 / (0.05 * fs));
        reset();
    }

    void reset() noexcept
    {
        fdn.reset();
        for (auto& s : shifter)
            s.reset();
        for (auto& d : diffuser)
            d.reset();
        for (auto& d : pre)
            d.reset();
        buildLine.reset();
        lp.reset();
        hp.reset();
        back = dryEnv = wetPower = ceiling = 0.0;
        quiet = 0;
        lastDecay = lastSize = -1.0;
        snap = true;
    }

    /** Level of the pitched return, for the editor. */
    double returnLevel() const noexcept { return std::sqrt (wetPower); }

    void process (const Params& p, float* l, float* r, int n) noexcept
    {
        setTargets (p);
        for (int i = 0; i < n; ++i)
        {
            double inL = std::isfinite (l[i]) ? std::clamp ((double) l[i], -32.0, 32.0) : 0.0;
            double inR = std::isfinite (r[i]) ? std::clamp ((double) r[i], -32.0, 32.0) : 0.0;
            if (p.mono)
                inL = inR = 0.5 * (inL + inR);

            const double preS = preTime.next();
            double pl = inL, pr = inR;
            pre[0].write (inL);
            pre[1].write (inR);
            if (preS >= 1.0)
            {
                pl = pre[0].read (preS);
                pr = pre[1].read (preS);
            }
            pre[0].advance();
            pre[1].advance();
            const double diff = diffusion.next();
            if (diff > 0.0)
            {
                pl += diff * (diffuser[0].process (pl) - pl);
                pr += diff * (diffuser[1].process (pr) - pr);
            }

            const double am = amount.next();
            buildLine.write (back);
            const double b = buildTime.next();
            const double fed = b >= 1.0 ? buildLine.read (b) : back;
            buildLine.advance();
            // a long tail stores a lot of energy: the return is held back when the network is already loud
            // up to the middle of the knob the loop of the chain's pedal, above it stronger
            const double over = std::max (0.0, am - 0.5);
            // tails longer than the pedal's (12 s) store more: the return is scaled down
            // once the input has stopped (and the delayed sound has entered) the tail may only fall: the level reached until
            // then is a ceiling that drops 60 dB in four decay times, and the return is closed when the tail is above it.
            // Without this, voices at or near unison make the loop grow.
            quiet = dryEnv > kPlaying ? 0 : quiet + 1;
            ceiling *= ceilingFall;
            if (p.freeze || (double) quiet < preS + b + 1.5 * fs)
                ceiling = std::max (ceiling, wetPower);
            const double under = wetPower > ceiling ? ceiling / wetPower : 1.0;
            const double feed = under * under * under * under * (0.6 * am + 1.8 * over * over) * std::min (1.0, std::sqrt (12.0 / std::max (0.1, lastDecay))) * fed / (1.0 + 40.0 * std::max (0.0, wetPower - 0.04));
            double a = 0.0, c = 0.0;
            fdn.process (pl + feed, pr + feed, a, c);
            wetPower += wetCoef * (0.5 * (a * a + c * c) - wetPower);

            const float mid = (float) (0.5 * (a + c));
            const double va = level[0].next(), vb = level[1].next();
            const double shifted = va * shifter[0].process (mid) + vb * shifter[1].process (mid);
            back = std::tanh (lp.process (hp.process (shifted / std::max (1.0, va + vb))) );
            if (! std::isfinite (back))
                back = 0.0;

            const double peak = std::max (std::abs (inL), std::abs (inR));
            dryEnv += (peak > dryEnv ? duckUp : duckDown) * (peak - dryEnv);
            const double ducked = 1.0 - duck.next() * std::min (1.0, 6.0 * dryEnv);
            const double w = width.next(), m = 0.5 * (a + c), s = 0.5 * w * (a - c);
            double wl = (m + s) * ducked, wr = (m - s) * ducked;

            const double mx = mix.next(), ang = mx * dsp::kPi * 0.5, trim = 1.0 - 0.11 * std::sin (2.0 * ang);
            const double dry = mx >= 1.0 ? 0.0 : std::cos (ang) * trim, wet = std::sin (ang) * trim;
            double yl = dry * inL + wet * wl, yr = dry * inR + wet * wr;
            if (p.mono)
                yl = yr = 0.5 * (yl + yr);
            if (! std::isfinite (yl) || ! std::isfinite (yr))
            {
                reset();
                yl = yr = 0.0;
            }
            l[i] = (float) std::clamp (yl, -32.0, 32.0);
            r[i] = (float) std::clamp (yr, -32.0, 32.0);
        }
    }

private:
    void set (dsp::SmoothedParam& s, double v) noexcept
    {
        if (snap)
            s.setCurrent (v);
        else
            s.setTarget (v);
    }

    void setTargets (const Params& p) noexcept
    {
        set (amount, p.amount);
        set (level[0], p.level[0]);
        set (level[1], p.level[1]);
        set (diffusion, p.diffusion);
        set (duck, p.duck);
        set (width, p.width);
        set (mix, p.mix);
        set (preTime, p.preSeconds * fs);
        set (buildTime, p.buildSeconds * fs);
        for (int k = 0; k < 2; ++k)
            shifter[k].setSemitones (p.pitch[k]);
        if (p.size != lastSize)
        {
            fdn.setSize (lastSize = p.size);
            lastDecay = -1.0;
        }
        if (p.decay != lastDecay || p.dampLow != lastLow || p.dampHigh != lastHigh)
        {
            lastDecay = p.decay;
            ceilingFall = std::pow (1.0e-6, 1.0 / (4.0 * std::max (0.1, p.decay) * fs));
            lastLow = p.dampLow;
            lastHigh = p.dampHigh;
            fdn.setDecay (p.decay * (1.0 - 0.9 * p.dampLow), p.decay, std::max (0.1, p.decay * (1.0 - p.dampHigh)));
        }
        fdn.setModulation (12.0 * p.modDepth, p.modRate);
        fdn.setFreeze (p.freeze);
        if (p.tone != lastTone || snap)
        {
            lastTone = p.tone;
            lp.set (dsp::SvfFilter::Mode::LowPass, 1500.0 * std::pow (8.0, p.tone), 0.6);
            hp.set (dsp::SvfFilter::Mode::HighPass, 200.0, 0.6);
        }
        snap = false;
    }

    static constexpr double kPlaying = 0.0056; ///< -45 dB: above it the input counts as playing

    double ceiling = 0.0, ceilingFall = 1.0;
    long long quiet = 0;
    double fs = 44100.0, back = 0.0, dryEnv = 0.0, wetPower = 0.0, duckUp = 0.0, duckDown = 0.0, wetCoef = 0.0,
           lastDecay = -1.0, lastSize = -1.0, lastLow = -1.0, lastHigh = -1.0, lastTone = -1.0;
    bool snap = true;
    dsp::Fdn fdn;
    dsp::PitchShifter shifter[2];
    dsp::Diffuser diffuser[2];
    dsp::FractionalDelay pre[2], buildLine;
    dsp::SvfFilter lp, hp;
    dsp::SmoothedParam amount, level[2], diffusion, duck, width, mix, preTime, buildTime;
};
} // namespace ofx::shimmer
