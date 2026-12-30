// Officina Feedback - engine. A pitch detector follows the held note; after the onset time the howl swells in.
// Tone: a sine at the harmonic of the note. String: a resonant loop tuned to the harmonic, excited by the signal and
// limited by its own saturation. Both follow the playing level: silence in, silence out. No latency.
#pragma once

#include "../../Octaver/src/NoteFollower.h"
#include "FeedbackIds.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/SmoothedParam.h>

#include <algorithm>
#include <cmath>

namespace ofx::feedback
{
struct Params
{
    int engine = kTone, harmonic = kUnison, range = kWide;
    double onsetSeconds = 0.3, swellSeconds = 0.4, decaySeconds = 0.1, amount = 0.5, sensitivity = 0.5, vibRate = 5.5,
           vibCents = 0.0, drive = 0.4, toneHz = 4874.0, fbToneHz = 12000.0, mix = 1.0, outGain = 1.0;
    bool driveOn = true, hold = false, mono = false;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int k = 0; k < kRanges; ++k)
            follower[k].prepare (fs, kLowest[k]);
        line.prepare ((int) (fs / 25.0) + 8);
        envUp = 1.0 - std::exp (-1.0 / (0.005 * fs));
        envDown = 1.0 - std::exp (-1.0 / (0.300 * fs));
        for (auto* s : { &gain, &amount, &mix, &out, &driveOn, &stringMix })
            s->prepare (fs, 20.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : follower)
            d.reset();
        line.reset();
        hz = note = held = swell = phase = vibPhase = env = loopLp = dcX = dcY = 0.0;
        tone[0] = tone[1] = toneIn[0] = toneIn[1] = fbLp = 0.0;
        ratio = 1.0;
        range = -1;
        snap = true;
    }

    double noteHz() const noexcept { return note; }
    double howlHz() const noexcept { return hz * ratio; }
    double growth() const noexcept { return swell; }

    void process (const Params& p, float* l, float* r, int n) noexcept
    {
        set (gain, std::pow (10.0, 1.5 * p.drive));
        set (amount, p.amount);
        set (mix, p.mix);
        set (out, p.outGain);
        set (driveOn, p.driveOn ? 1.0 : 0.0);
        set (stringMix, p.engine == kString ? 1.0 : 0.0);
        snap = false;
        if (p.range != range)
        {
            range = std::clamp (p.range, 0, kRanges - 1);
            follower[range].reset();
        }
        auto& det = follower[range];
        const double lowest = kLowest[range], highest = kHighest[range];
        const double threshold = std::pow (10.0, (-20.0 - 60.0 * p.sensitivity) / 20.0);
        const double warped = std::tan (0.5 * dsp::kTwoPi * std::min (p.toneHz, 0.45 * fs) / fs);
        const double toneB = warped / (1.0 + warped), toneA = (1.0 - warped) / (1.0 + warped);
        const double fbA = 1.0 - std::exp (-dsp::kTwoPi * std::min (p.fbToneHz, 0.45 * fs) / fs);
        const double loopA = 1.0 - std::exp (-dsp::kTwoPi * std::min (5000.0, 0.4 * fs) / fs);
        const double grow = 1.0 - std::exp (-1.0 / (p.swellSeconds * fs));
        const double fade = 1.0 - std::exp (-1.0 / (p.decaySeconds * fs));
        const double glide = 1.0 - std::exp (-1.0 / (0.050 * fs));

        for (int i = 0; i < n; ++i)
        {
            double x[2] = { clean (l[i]), clean (r[i]) };
            if (p.mono)
                x[0] = x[1] = 0.5 * (x[0] + x[1]);
            const double in = 0.5 * (x[0] + x[1]);
            const bool heard = det.push (in);
            if (heard || (note > 0.0 && det.silentFor() > 0.06))
            {
                // the range is that of the note that is played
                const bool loud = heard && env > threshold && det.hz() >= 0.97 * lowest && det.hz() <= 1.03 * highest;
                const double now = loud ? det.hz() : 0.0;
                if (! p.hold)
                {
                    if (now <= 0.0 || note <= 0.0 || std::abs (std::log2 (now / note)) > 1.0 / 24.0)
                    {
                        note = now;
                        held = 0.0;
                    }
                    if (now > 0.0)
                        hz = now;
                }
            }
            if (! p.hold)
            {
                const double peak = std::max (std::abs (x[0]), std::abs (x[1]));
                env += (peak > env ? envUp : envDown) * (peak - env);
                if (env < 1.0e-9)
                    env = 0.0;
            }
            held = note > 0.0 ? held + 1.0 / fs : 0.0;
            // with Hold on the howl stays as it is, whatever is played
            if (! p.hold)
                swell += held > p.onsetSeconds ? grow * (1.0 - swell) : -fade * swell;
            if (swell < 1.0e-6 && held <= p.onsetSeconds)
                swell = 0.0;

            double want = 1.0;
            switch (p.harmonic)
            {
                case kOctave: want = 2.0; break;
                case kFifth: want = 1.5; break;
                case kTwoOctaves: want = 4.0; break;
                case kAuto:
                {
                    const double past = held - p.onsetSeconds;
                    want = past > 4.0 * p.swellSeconds + 2.0 ? 3.0 : past > 2.0 * p.swellSeconds + 0.8 ? 2.0 : 1.0;
                    if (p.hold)
                        want = ratio;
                    break;
                }
                default: break;
            }
            if (swell == 0.0)
                ratio = p.harmonic == kAuto ? 1.0 : want;
            else
                ratio += glide * (want - ratio);
            vibPhase += p.vibRate / fs;
            vibPhase -= std::floor (vibPhase);
            const double bend = p.vibCents > 0.0 ? std::pow (2.0, p.vibCents * std::sin (dsp::kTwoPi * vibPhase) / 1200.0) : 1.0;
            const double f = std::clamp (hz * ratio * bend, 0.0, 0.4 * fs);
            const double level = std::min (env, 0.7);

            phase += f / fs;
            phase -= std::floor (phase);
            const double sine = std::sin (dsp::kTwoPi * phase);

            double loop = 0.0;
            const double sm = stringMix.next();
            if (sm > 0.0 && f > 25.0)
            {
                // the input, brought to a fixed level, plus its rectified copy (which holds the even harmonics)
                const double unit = env > threshold ? in / (env + 1.0e-3) : 0.0;
                const double rect = std::abs (unit);
                dcY = rect - dcX + 0.995 * dcY;
                dcX = rect;
                // a fifth is in neither of them: there the loop is excited by the tone at its own pitch
                const bool fifth = std::abs (ratio - 1.5) < 0.2;
                const double excite = 0.04 * (fifth ? (unit != 0.0 ? sine : 0.0) : unit + (ratio > 1.2 ? dcY : 0.0));
                // the period minus the delay of the loop's low-pass and the one sample of the write
                const double period = std::clamp (fs / f - (1.0 - loopA) / loopA, 2.0, fs / 25.0);
                const double delayed = line.read (period - 1.0);
                loopLp += loopA * (delayed - loopLp);
                const double v = std::tanh (excite * swell + (0.55 + 0.5 * swell) * loopLp);
                line.advance();
                line.write (v);
                loop = v;
            }
            const double howlWave = sine + sm * (1.3 * loop - sine);
            fbLp += fbA * (howlWave - fbLp);
            if (std::abs (fbLp) < 1.0e-20)
                fbLp = 0.0;
            const double howl = amount.next() * swell * level * (p.fbToneHz < 11990.0 ? fbLp : howlWave);

            const double g = gain.next(), on = driveOn.next(), m = mix.next(), og = out.next();
            const double makeUp = 0.9 / std::pow (g, 0.6);
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                const double driven = std::tanh (x[c] * g) * makeUp;
                tone[c] = toneB * (driven + toneIn[c]) + toneA * tone[c];
                toneIn[c] = driven;
                if (std::abs (tone[c]) < 1.0e-20)
                    tone[c] = 0.0;
                const double direct = x[c] + on * (tone[c] - x[c]);
                o[c] = (x[c] + m * (direct + howl - x[c])) * og;
            }
            if (p.mono)
                o[0] = o[1] = 0.5 * (o[0] + o[1]);
            if (! std::isfinite (o[0]) || ! std::isfinite (o[1]))
            {
                reset();
                o[0] = o[1] = 0.0;
            }
            l[i] = (float) std::clamp (o[0], -32.0, 32.0);
            r[i] = (float) std::clamp (o[1], -32.0, 32.0);
        }
    }

private:
    static double clean (float v) noexcept { return std::isfinite (v) ? std::clamp ((double) v, -32.0, 32.0) : 0.0; }
    void set (dsp::SmoothedParam& s, double v) noexcept
    {
        if (snap)
            s.setCurrent (v);
        else
            s.setTarget (v);
    }

    double fs = 44100.0, hz = 0.0, note = 0.0, held = 0.0, swell = 0.0, phase = 0.0, vibPhase = 0.0, env = 0.0, envUp = 0.0,
           envDown = 0.0, ratio = 1.0, loopLp = 0.0, dcX = 0.0, dcY = 0.0, fbLp = 0.0, tone[2] = {}, toneIn[2] = {};
    int range = -1;
    bool snap = true;
    static constexpr double kLowest[kRanges] = { 70.0, 30.0, 40.0 }, kHighest[kRanges] = { 1400.0, 500.0, 1400.0 };
    follow::NoteFollower follower[kRanges];
    dsp::FractionalDelay line;
    dsp::SmoothedParam gain, amount, mix, out, driveOn, stringMix;
};
} // namespace ofx::feedback
