// OfficinaFX Rig Chain - overdrive, distortion and fuzz (4x oversampled). GPLv3.
#pragma once

#include "Pedal.h"

#include <ofx/dsp/AlignedOversampler.h>
#include <ofx/dsp/Biquad.h>

namespace ofx::rigchain
{
/** One-pole filter (bilinear); low-pass and its complement. */
struct Pole
{
    double b = 0.0, a = 0.0, z = 0.0, x1 = 0.0;
    void set (double fs, double hz) noexcept
    {
        const double g = std::tan (juce::MathConstants<double>::pi * std::min (hz, 0.45 * fs) / fs);
        b = g / (1.0 + g);
        a = (1.0 - g) / (1.0 + g);
    }
    void reset() noexcept { z = x1 = 0.0; }
    double lp (double x) noexcept
    {
        z = b * (x + x1) + a * z;
        x1 = x;
        if (std::abs (z) < 1.0e-20)
            z = 0.0;
        return z;
    }
    double hp (double x) noexcept { return x - lp (x); }
};

/** x / sqrt (1 + x^2) without most of its aliases: the mean of the curve between the last sample and
    this one, from its integral sqrt (1 + x^2). */
struct SoftClip
{
    double last = 0.0, integral = 1.0;
    void reset() noexcept
    {
        last = 0.0;
        integral = 1.0;
    }
    double process (double x) noexcept
    {
        const double next = std::sqrt (1.0 + x * x), step = x - last;
        const double middle = 0.5 * (x + last);
        const double y = std::abs (step) > 1.0e-6 ? (next - integral) / step : middle / std::sqrt (1.0 + middle * middle);
        last = x;
        integral = next;
        return y;
    }
};

/** Common frame: 4x oversampling around shape(), which also includes all the voicing filters. */
class DrivePedal : public Pedal
{
public:
    void prepare (double sampleRate, int maxBlock) override
    {
        fs = 4.0 * sampleRate;
        os.prepare (maxBlock, 2);
        drive.prepare (fs);
        level.prepare (fs);
        for (auto& d : dc)
            d.set (fs, 12.0);
        prepareVoice();
        reset();
    }
    void reset() override
    {
        os.reset();
        drive.reset();
        level.reset();
        for (auto& d : dc)
            d.reset();
        lastTone = -1.0f;
        resetVoice();
    }
    int latency() const override { return os.getLatencySamples(); }
    void process (float* l, float* r, int n) override
    {
        float* channels[2] = { l, r };
        juce::dsp::AudioBlock<float> block (channels, 2, (size_t) n);
        auto up = os.upsample (block);
        float* ul = up.getChannelPointer (0);
        float* ur = up.getChannelPointer (1);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const double g = drive.next(), v = level.next();
            ul[i] = (float) (dc[0].hp (shape (0, ul[i], g)) * v);
            ur[i] = (float) (dc[1].hp (shape (1, ur[i], g)) * v);
        }
        os.downsample (up, block);
    }

protected:
    virtual void prepareVoice() = 0;
    virtual void resetVoice() = 0;
    virtual double shape (int channel, double x, double gain) noexcept = 0;
    /** Level knob: silent at 0, the voiced level at 0.5, +12 dB at 1. */
    static double levelLaw (float k) noexcept { return 4.0 * k * k; }

    double fs = 176400.0;
    float lastTone = -1.0f;
    Knob drive, level;

private:
    dsp::AlignedOversampler os;
    Pole dc[2];
};

/** Mid hump into a soft symmetric clipper, in parallel with the clean signal, then a steep low-pass. */
class OverdrivePedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (30.0 * std::pow (10.0, (k[0] - 0.5) * 1.4));
        level.set (dbGain (-10.3) * levelLaw (k[2]));
        if (k[1] != lastTone)
        {
            lastTone = k[1];
            const double hz = 3100.0 * std::pow (2.0, (k[1] - 0.5) * 2.4);
            for (auto& v : voice)
            {
                v.lp[0].setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, hz, 0.5412));
                v.lp[1].setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, hz, 1.3066));
            }
        }
    }

protected:
    void prepareVoice() override
    {
        for (auto& v : voice)
            v.hp.set (fs, 720.0);
    }
    void resetVoice() override
    {
        for (auto& v : voice)
        {
            v.hp.reset();
            v.lp[0].reset();
            v.lp[1].reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        auto& v = voice[c];
        constexpr double ceiling = 0.24;
        const double d = v.hp.hp (x) * g / ceiling;
        const double clipped = ceiling * d / std::sqrt (std::sqrt (1.0 + d * d * d * d));
        return v.lp[1].process (v.lp[0].process (x + clipped));
    }

private:
    struct Voice
    {
        Pole hp;
        dsp::Biquad lp[2];
    } voice[2];
};

/** High gain into a hard clipper, then the mid contour and the tone low-pass. */
class DistortionPedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (450.0 * std::pow (10.0, (k[0] - 0.5) * 2.0));
        level.set (dbGain (-29.0) * levelLaw (k[3]));
        const double contourDb = (k[1] - 0.5) * 24.0;
        if (contourDb != lastContour)
        {
            lastContour = contourDb;
            for (auto& v : voice)
                v.contour.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, 700.0, 0.8, contourDb));
        }
        if (k[2] != lastTone)
        {
            lastTone = k[2];
            const double hz = 4400.0 * std::pow (2.0, (k[2] - 0.5) * 3.0);
            for (auto& v : voice)
                v.lp.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, hz, 0.6));
        }
    }

protected:
    void prepareVoice() override
    {
        for (auto& v : voice)
        {
            v.hp.set (fs, 150.0);
            v.mid.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, 800.0, 0.7, 3.0));
        }
        lastContour = 1000.0;
    }
    void resetVoice() override
    {
        lastContour = 1000.0;
        for (auto& v : voice)
        {
            v.hp.reset();
            v.mid.reset();
            v.contour.reset();
            v.lp.reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        auto& v = voice[c];
        const double y = juce::jlimit (-1.0, 1.0, v.mid.process (v.hp.hp (x)) * g);
        return v.lp.process (v.contour.process (y));
    }

private:
    struct Voice
    {
        Pole hp;
        dsp::Biquad mid, contour, lp;
    } voice[2];
    double lastContour = 1000.0;
};

/** Two asymmetric clipping stages with a light gate in front, dark output voicing. */
class FuzzPedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (60.0 * std::pow (10.0, (k[0] - 0.5) * 1.8));
        level.set (dbGain (-40.6) * levelLaw (k[2]));
        if (k[1] != lastTone)
        {
            lastTone = k[1];
            const double hz = 1800.0 * std::pow (2.0, (k[1] - 0.5) * 3.0);
            for (auto& v : voice)
                v.tone.set (fs, hz);
        }
    }

protected:
    void prepareVoice() override
    {
        envDecay = std::exp (-1.0 / (0.030 * fs));
        for (auto& v : voice)
        {
            v.in.set (fs, 25.0);
            v.between.set (fs, 30.0);
            v.dark.set (fs, 7500.0);
            v.shelf.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 900.0, 0.6, 14.8));
            v.hump.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, 420.0, 0.9, 4.0));
        }
    }
    void resetVoice() override
    {
        for (auto& v : voice)
        {
            v.in.reset();
            v.between.reset();
            v.tone.reset();
            v.dark.reset();
            v.shelf.reset();
            v.hump.reset();
            v.env = 0.0;
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        auto& v = voice[c];
        double y = v.in.hp (x);
        v.env = std::max (std::abs (y), v.env * envDecay);
        constexpr double gate = 0.0008; // about -62 dBFS
        const double e2 = v.env * v.env;
        y *= e2 / (e2 + gate * gate);
        y = clip (y * g, 1.0, 0.8);
        y = clip (v.between.hp (y) * 6.0, 1.0, 0.85);
        return v.dark.lp (v.tone.lp (v.hump.process (v.shelf.process (y))));
    }

private:
    static double clip (double x, double up, double down) noexcept
    {
        const double lim = x >= 0.0 ? up : down;
        return lim * std::tanh (x / lim);
    }
    struct Voice
    {
        Pole in, between, tone, dark;
        dsp::Biquad shelf, hump;
        double env = 0.0;
    } voice[2];
    double envDecay = 0.0;
};
} // namespace ofx::rigchain
