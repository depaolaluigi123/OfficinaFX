// OfficinaFX Rig Chain - further drive pedals. GPLv3.
#pragma once

#include "DrivePedals.h"
#include "DynPedals2.h"
#include "ModPedals.h"

#include <ofx/dsp/FractionalDelay.h>
#include "../../Octaver/src/NoteFollower.h"

namespace ofx::rigchain
{
inline void setBiquad (dsp::Biquad& f, dsp::BiquadType type, double fs, double hz, double q, double db = 0.0) noexcept
{
    f.setCoeffs (dsp::makeBiquadCoeffs (type, fs, std::min (hz, 0.45 * fs), q, db));
}

/** Two cascaded clipping stages, tight lows, three band EQ and a 7 kHz low-pass. */
class HighGainPedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (HighGain);
        drive.set (8.0 * std::pow (10.0, 1.8 * k[0]));
        level.set (dbGain (-20.5) * levelLaw (k[5]));
        const float now[4] = { k[1], k[2], k[3], k[4] };
        if (std::equal (now, now + 4, eq) && lastTone >= 0.0f)
            return;
        std::copy (now, now + 4, eq);
        lastTone = 0.0f;
        for (auto& v : voice)
        {
            setBiquad (v.low, dsp::BiquadType::LowShelf, fs, 150.0, 0.7, knobValue (info.knobs[1], k[1]));
            setBiquad (v.mid, dsp::BiquadType::Peak, fs, knobValue (info.knobs[3], k[3]), 0.8, knobValue (info.knobs[2], k[2]));
            setBiquad (v.high, dsp::BiquadType::HighShelf, fs, 3000.0, 0.7, knobValue (info.knobs[4], k[4]));
        }
    }

protected:
    void prepareVoice() override
    {
        for (auto& v : voice)
        {
            v.in.set (fs, 100.0);
            v.between.set (fs, 100.0);
            v.soften.set (fs, 9000.0);
            setBiquad (v.presence, dsp::BiquadType::Peak, fs, 1000.0, 0.8, 4.0);
            setBiquad (v.lp, dsp::BiquadType::LowPass, fs, 7000.0, 0.707);
        }
    }
    void resetVoice() override
    {
        for (auto& v : voice)
        {
            v.in.reset();
            v.between.reset();
            v.soften.reset();
            for (auto* f : { &v.low, &v.mid, &v.high, &v.presence, &v.lp })
                f->reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        auto& v = voice[c];
        double y = std::tanh (v.in.hp (x) * g);
        y = std::tanh (v.between.hp (v.soften.lp (y)) * 4.0);
        y = v.low.process (y);
        y = v.high.process (v.mid.process (y));
        return v.lp.process (v.presence.process (y));
    }

private:
    struct Voice
    {
        Pole in, between, soften;
        dsp::Biquad low, mid, high, presence, lp;
    } voice[2];
    float eq[4] = {};
};

/** Driven path (above 200 Hz) mixed with the clean signal, which is delayed by the oversampler latency:
    at blend 0 with a flat EQ the output is the input, only delayed. */
class BassDrivePedal : public Pedal
{
public:
    void prepare (double sampleRate, int maxBlock) override
    {
        fs = sampleRate;
        os.prepare (maxBlock, 2);
        wet.setSize (2, maxBlock);
        for (int c = 0; c < 2; ++c)
        {
            dry[c].prepare (os.getLatencySamples() + 4);
            hp[c].set (4.0 * fs, 200.0);
            lp[c].set (4.0 * fs, 5000.0);
            dc[c].set (4.0 * fs, 12.0);
            low[c].prepare (fs);
            high[c].prepare (fs);
        }
        drive.prepare (4.0 * fs);
        for (auto* k : { &blend, &bass, &treble, &level })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        os.reset();
        for (int c = 0; c < 2; ++c)
        {
            dry[c].reset();
            hp[c].reset();
            lp[c].reset();
            dc[c].reset();
            low[c].reset();
            high[c].reset();
        }
        for (auto* k : { &drive, &blend, &bass, &treble, &level })
            k->reset();
        counter = 0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (BassDrive);
        drive.set (3.0 * std::pow (10.0, 1.8 * k[0]));
        blend.set (k[1]);
        bass.set (knobValue (info.knobs[2], k[2]));
        treble.set (knobValue (info.knobs[3], k[3]));
        level.set (4.0 * k[4] * k[4]);
    }
    int latency() const override { return os.getLatencySamples(); }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int c = 0; c < 2; ++c)
            wet.copyFrom (c, 0, io[c], n);
        juce::dsp::AudioBlock<float> block (wet.getArrayOfWritePointers(), 2, (size_t) n);
        auto up = os.upsample (block);
        float* u[2] = { up.getChannelPointer (0), up.getChannelPointer (1) };
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const double g = drive.next();
            for (int c = 0; c < 2; ++c)
                u[c][i] = (float) (0.16 * dc[c].hp (lp[c].lp (std::tanh (hp[c].hp (u[c][i]) * g))));
        }
        os.downsample (up, block);
        const int lat = os.getLatencySamples();
        for (int i = 0; i < n; ++i)
        {
            const double b = blend.next(), lo = bass.next(), hi = treble.next(), v = level.next();
            if (counter == 0)
                for (int c = 0; c < 2; ++c)
                {
                    low[c].set (dsp::SvfFilter::Mode::LowShelf, 120.0, 0.7, lo);
                    high[c].set (dsp::SvfFilter::Mode::HighShelf, 2500.0, 0.7, hi);
                }
            counter = (counter + 1) & 15;
            for (int c = 0; c < 2; ++c)
            {
                dry[c].write (io[c][i]);
                const double clean = dry[c].tapAt (lat);
                dry[c].advance();
                const double mixed = clean + b * (wet.getSample (c, i) - clean);
                io[c][i] = (float) (high[c].process (low[c].process (mixed)) * v);
            }
        }
    }

private:
    double fs = 44100.0;
    int counter = 0;
    dsp::AlignedOversampler os;
    juce::AudioBuffer<float> wet;
    dsp::FractionalDelay dry[2];
    Pole hp[2], lp[2], dc[2];
    dsp::SvfFilter low[2], high[2];
    Knob drive, blend, bass, treble, level;
};

/** Full-wave rectifier (the octave up), its DC removed, then a clipper. */
class OctaveFuzzPedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (6.0 * std::pow (10.0, 1.4 * k[0]));
        octave = k[1];
        level.set (dbGain (-13.5) * levelLaw (k[3]));
        if (k[2] != lastTone)
        {
            lastTone = k[2];
            for (auto& v : voice)
                v.tone.set (fs, 3000.0 * std::pow (2.0, (k[2] - 0.5) * 3.0));
        }
    }

protected:
    void prepareVoice() override
    {
        for (auto& v : voice)
        {
            v.in.set (fs, 80.0);
            v.dc.set (fs, 60.0);
        }
        glide = 1.0 - std::exp (-1.0 / (0.020 * fs));
    }
    void resetVoice() override
    {
        for (auto& v : voice)
        {
            v.in.reset();
            v.dc.reset();
            v.tone.reset();
        }
        mixed[0] = mixed[1] = -1.0;
    }
    double shape (int c, double x, double g) noexcept override
    {
        auto& v = voice[c];
        double& o = mixed[c];
        o = o < 0.0 ? octave : o + glide * (octave - o);
        const double in = v.in.hp (x);
        const double up = v.dc.hp (2.0 * std::abs (in));
        return v.tone.lp (std::tanh (((1.0 - o) * in + o * up) * g));
    }

private:
    struct Voice
    {
        Pole in, dc, tone;
    } voice[2];
    double octave = 0.7, glide = 0.0, mixed[2] = { -1.0, -1.0 };
};

/** Soft, slightly asymmetric stage with an active EQ and an optional simulated loudspeaker. */
class PreampPedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Preamp);
        drive.set (dbGain (36.0 * k[0]));
        level.set (dbGain (-22.0 * k[0]) * levelLaw (k[5]));
        speaker = stepIndex (info.knobs[4], k[4]) == 1 ? 1.0 : 0.0;
        const float now[3] = { k[1], k[2], k[3] };
        if (std::equal (now, now + 3, eq) && lastTone >= 0.0f)
            return;
        std::copy (now, now + 3, eq);
        lastTone = 0.0f;
        for (auto& v : voice)
        {
            setBiquad (v.low, dsp::BiquadType::LowShelf, fs, 120.0, 0.7, knobValue (info.knobs[1], k[1]));
            setBiquad (v.mid, dsp::BiquadType::Peak, fs, 600.0, 0.7, knobValue (info.knobs[2], k[2]));
            setBiquad (v.high, dsp::BiquadType::HighShelf, fs, 3000.0, 0.7, knobValue (info.knobs[3], k[3]));
        }
    }

protected:
    void prepareVoice() override
    {
        for (auto& v : voice)
        {
            setBiquad (v.cabHp, dsp::BiquadType::HighPass, fs, 80.0, 0.8);
            setBiquad (v.bump, dsp::BiquadType::Peak, fs, 2500.0, 1.0, 4.0);
            setBiquad (v.cabLp[0], dsp::BiquadType::LowPass, fs, 5000.0, 0.5412);
            setBiquad (v.cabLp[1], dsp::BiquadType::LowPass, fs, 5000.0, 1.3066);
        }
        glide = 1.0 - std::exp (-1.0 / (0.010 * fs));
    }
    void resetVoice() override
    {
        for (auto& v : voice)
        {
            for (auto* f : { &v.low, &v.mid, &v.high, &v.cabHp, &v.bump, &v.cabLp[0], &v.cabLp[1] })
                f->reset();
            v.cab = -1.0;
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        auto& v = voice[c];
        constexpr double ceiling = 0.5, bias = 0.2, tb = 0.197375320224904;
        double y = ceiling * (std::tanh (x * g / ceiling + bias) - tb) / (1.0 - tb * tb);
        y = v.high.process (v.mid.process (v.low.process (y)));
        const double boxed = v.cabLp[1].process (v.cabLp[0].process (v.bump.process (v.cabHp.process (y))));
        v.cab = v.cab < 0.0 ? speaker : v.cab + glide * (speaker - v.cab);
        return y + v.cab * (boxed - y);
    }

private:
    struct Voice
    {
        dsp::Biquad low, mid, high, cabHp, bump, cabLp[2];
        double cab = -1.0;
    } voice[2];
    float eq[3] = {};
    double speaker = 0.0, glide = 0.0;
};

/** Sample and hold plus quantisation; not oversampled, the aliasing is the effect. */
class BitCrusherPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        mix.prepare (fs);
        reset();
    }
    void reset() override
    {
        mix.reset();
        for (auto& p : tone)
            p.reset();
        held[0] = held[1] = 0.0;
        phase = 1.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (BitCrusher);
        steps = std::pow (2.0, std::round (knobValue (info.knobs[0], k[0])) - 1.0);
        advance = std::min (1.0, knobValue (info.knobs[1], k[1]) / fs);
        for (auto& p : tone)
            p.set (fs, 1000.0 * std::pow (20.0, (double) k[2]));
        mix.set (k[3]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            phase += advance;
            const bool take = phase >= 1.0;
            if (take)
                phase -= std::floor (phase);
            double dry, wet;
            mixLaw (mix.next(), dry, wet);
            for (int c = 0; c < 2; ++c)
            {
                const double x = io[c][i];
                if (take)
                    held[c] = std::round (juce::jlimit (-4.0, 4.0, x) * steps) / steps;
                io[c][i] = (float) (dry * x + wet * tone[c].lp (held[c]));
            }
        }
    }

private:
    double fs = 44100.0, steps = 128.0, advance = 1.0, phase = 1.0, held[2] = {};
    Pole tone[2];
    Knob mix;
};

/** Gentle saturation, speed wobble and the narrowing of a worn tape. */
class TapeSatPedal : public DrivePedal
{
public:
    void prepare (double sampleRate, int maxBlock) override
    {
        base = sampleRate;
        for (auto& d : line)
            d.prepare ((int) (0.006 * base) + 8);
        depth.prepare (base, 50.0);
        DrivePedal::prepare (sampleRate, maxBlock);
    }
    void reset() override
    {
        for (auto& d : line)
            d.reset();
        depth.reset();
        phase[0] = phase[1] = 0.0;
        DrivePedal::reset();
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (std::pow (10.0, 1.3 * k[0]));
        level.set (levelLaw (k[4]));
        depth.set (k[1]);
        const float now[2] = { k[2], k[3] };
        if (std::equal (now, now + 2, last) && lastTone >= 0.0f)
            return;
        std::copy (now, now + 2, last);
        lastTone = 0.0f;
        for (auto& v : voice)
        {
            v.hp.set (fs, 20.0 + 130.0 * k[3]);
            v.lp.set (fs, 18000.0 * std::pow (0.2, (double) k[3]));
            setBiquad (v.tilt, dsp::BiquadType::HighShelf, fs, 3000.0, 0.7, 12.0 * (k[2] - 0.5));
        }
    }
    void process (float* l, float* r, int n) override
    {
        DrivePedal::process (l, r, n);
        for (int i = 0; i < n; ++i)
        {
            const double d = depth.next();
            for (int c = 0; c < 2; ++c)
                phase[c] = std::fmod (phase[c] + (c == 0 ? 0.9 : 5.3) / base, 1.0);
            const double wobble = 0.0009 * d * std::sin (juce::MathConstants<double>::twoPi * phase[0])
                                  + 0.00006 * d * std::sin (juce::MathConstants<double>::twoPi * phase[1]);
            const double samples = (0.0012 + wobble) * base;
            l[i] = (float) line[0].process (l[i], samples);
            r[i] = (float) line[1].process (r[i], samples);
        }
    }

protected:
    void prepareVoice() override {}
    void resetVoice() override
    {
        for (auto& v : voice)
        {
            v.hp.reset();
            v.lp.reset();
            v.tilt.reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        auto& v = voice[c];
        const double y = std::tanh (x * g * 1.5) / (1.5 * std::pow (g, 0.55));
        return v.tilt.process (v.lp.lp (v.hp.hp (y)));
    }

private:
    struct Voice
    {
        Pole hp, lp;
        dsp::Biquad tilt;
    } voice[2];
    float last[2] = {};
    double base = 44100.0, phase[2] = {};
    dsp::FractionalDelay line[2];
    Knob depth;
};

/** A mild distortion plus a sine at the pitch of a held note that swells in like acoustic feedback. */
class FeedbackerPedal : public Pedal
{
public:
    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        follower.prepare (fs);
        env.set (fs, 0.005, 0.300);
        for (auto* k : { &gain, &amount, &level })
            k->prepare (fs);
        reset();
    }
    void reset() override
    {
        follower.reset();
        env.reset();
        for (auto* k : { &gain, &amount, &level })
            k->reset();
        for (auto& p : tone)
            p.reset();
        hz = note = held = swell = phase = 0.0;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (Feedbacker);
        gain.set (std::pow (10.0, 1.5 * k[0]));
        amount.set (k[1]);
        static constexpr double ratios[3] = { 1.0, 2.0, 1.5 };
        ratio = ratios[stepIndex (info.knobs[2], k[2])];
        for (auto& p : tone)
            p.set (fs, 1000.0 * std::pow (14.0, (double) k[3]));
        level.set (4.0 * k[4] * k[4]);
    }
    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const bool heard = follower.push (0.5 * ((double) l[i] + r[i]));
            if (heard || (note > 0.0 && follower.silentFor() > 0.06))
            {
                const double now = heard ? follower.hz() : 0.0;
                if (now <= 0.0 || note <= 0.0 || std::abs (std::log2 (now / note)) > 1.0 / 24.0)
                {
                    note = now;
                    held = 0.0;
                }
                if (now > 0.0)
                    hz = now;
            }
            held = note > 0.0 ? held + 1.0 / fs : 0.0;
            // after 0.3 s on the same note the tone grows for about a second
            swell += held > 0.3 ? (1.0 - swell) / (0.4 * fs) : -swell / (0.1 * fs);
            const double e = env.next (linkedPeak (l[i], r[i]));
            phase = std::fmod (phase + hz * ratio / fs, 1.0);
            const double tail = amount.next() * swell * std::min (e, 0.7) * std::sin (juce::MathConstants<double>::twoPi * phase);
            const double g = gain.next(), v = level.next();
            const double makeUp = 0.9 / std::pow (g, 0.6);
            for (int c = 0; c < 2; ++c)
                io[c][i] = (float) (v * (tone[c].lp (std::tanh (io[c][i] * g) * makeUp) + tail));
        }
    }

private:
    double fs = 44100.0, hz = 0.0, note = 0.0, held = 0.0, swell = 0.0, phase = 0.0, ratio = 1.0;
    follow::NoteFollower follower;
    Follower env;
    Pole tone[2];
    Knob gain, amount, level;
};
} // namespace ofx::rigchain
