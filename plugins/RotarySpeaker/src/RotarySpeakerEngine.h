// Officina Rotary Speaker - engine: drive (4x oversampled) -> crossover -> turning horn and drum -> two microphones
// -> cabinet. No allocation after prepare().
#pragma once

#include <ofx/dsp/AlignedOversampler.h>
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/SmoothedParam.h>

#include <algorithm>
#include <cmath>

namespace ofx::rotary
{
struct Params
{
    int speed = 1; ///< 0 brake, 1 slow, 2 fast (Speed in RotarySpeakerIds.h)
    double slowHz[2] { 0.8, 0.7 }, fastHz[2] { 6.7, 5.7 };   ///< horn, drum
    double accel[2] { 0.3, 1.3 }, decel[2] { 0.3, 1.3 };     ///< time constants (s)
    double crossover = 800.0, drive = 0.2, toneDb = 0.0, balance = 0.5, distance = 0.3, angleDeg = 90.0, width = 1.0,
           cabinet = 0.0, doppler[2] { 1.0, 1.0 }, depth[2] { 1.0, 1.0 }, mix = 1.0, outGain = 1.0;
    bool mono = false;
};

class Engine
{
public:
    static constexpr int kChunk = 256;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        over.prepare (kChunk, 2);
        split.prepare (fs, 2);
        for (auto& d : line)
            d.prepare ((int) (0.004 * fs) + 8);
        for (auto& d : early)
            d.prepare ((int) (0.012 * fs) + 8);
        for (auto& d : dryLine)
            d.prepare (over.getLatencySamples() + 8);
        for (auto* p : { &gain, &makeup })
            p->prepare (fs, 20.0);
        for (auto* p : { &balance, &near_, &angle, &width, &cab, &mix, &out, &dop[0], &dop[1], &am[0], &am[1] })
            p->prepare (fs, 20.0);
        reset();
    }

    int latency() const noexcept { return over.getLatencySamples(); }

    void reset() noexcept
    {
        over.reset();
        split.reset();
        for (auto& d : line)
            d.reset();
        for (auto& d : early)
            d.reset();
        for (auto& d : dryLine)
            d.reset();
        for (auto& c : body)
            for (auto& b : c)
                b.reset();
        for (auto& b : shelf)
            b.reset();
        phase[0] = phase[1] = 0.0;
        speed[0] = speed[1] = -1.0;
        lastTone = lastXo = -1.0e9;
        snap = true;
    }

    double speedHz (int rotor) const noexcept { return std::max (0.0, speed[rotor]); }
    double rotorPhase (int rotor) const noexcept { return phase[rotor]; }

    void process (const Params& p, float* l, float* r, int n) noexcept
    {
        setTargets (p);
        for (int pos = 0; pos < n; pos += kChunk)
            chunk (p, l + pos, r + pos, std::min (kChunk, n - pos));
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
        const double g = 1.0 + 8.0 * p.drive;
        set (gain, g);
        set (makeup, std::pow (g, -0.7));
        set (balance, p.balance);
        set (near_, 1.0 - 0.6 * p.distance);
        set (angle, p.angleDeg / 360.0);
        set (width, p.width);
        set (cab, p.cabinet);
        set (mix, p.mix);
        set (out, p.outGain);
        for (int k = 0; k < 2; ++k)
        {
            set (dop[k], p.doppler[k]);
            set (am[k], p.depth[k]);
        }
        if (p.crossover != lastXo)
            split.setFrequency (0, lastXo = p.crossover);
        if (p.toneDb != lastTone)
        {
            lastTone = p.toneDb;
            for (auto& b : shelf)
                b.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 2500.0, 0.7071, p.toneDb));
        }
        if (snap)
        {
            using T = dsp::BiquadType;
            for (auto& c : body)
            {
                c[0].setCoeffs (dsp::makeBiquadCoeffs (T::Peak, fs, 130.0, 1.6, 5.0));
                c[1].setCoeffs (dsp::makeBiquadCoeffs (T::Peak, fs, 420.0, 2.0, -3.0));
                c[2].setCoeffs (dsp::makeBiquadCoeffs (T::Peak, fs, 2100.0, 1.4, 3.0));
                c[3].setCoeffs (dsp::makeBiquadCoeffs (T::LowPass, fs, 6500.0, 0.7071));
            }
        }
        snap = false;
    }

    void chunk (const Params& p, float* l, float* r, int n) noexcept
    {
        float up0[kChunk], up1[kChunk] = {}, dryL[kChunk], dryR[kChunk];
        for (int i = 0; i < n; ++i)
        {
            float a = std::isfinite (l[i]) ? juce::jlimit (-32.0f, 32.0f, l[i]) : 0.0f;
            float b = std::isfinite (r[i]) ? juce::jlimit (-32.0f, 32.0f, r[i]) : 0.0f;
            if (p.mono)
                a = b = 0.5f * (a + b);
            dryL[i] = a;
            dryR[i] = b;
            up0[i] = 0.5f * (a + b);
        }
        float* chans[2] = { up0, up1 };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
        auto up = over.upsample (block);
        {
            float* x = up.getChannelPointer (0);
            const int m = (int) up.getNumSamples();
            const int factor = m / n;
            double g = 1.0, mk = 1.0;
            for (int i = 0; i < m; ++i)
            {
                if (i % factor == 0)
                {
                    g = gain.next();
                    mk = makeup.next();
                }
                x[i] = (float) (std::tanh ((double) x[i] * g) * mk);
            }
        }
        over.downsample (up, block);

        double accelK[2], decelK[2], target[2];
        for (int k = 0; k < 2; ++k)
        {
            accelK[k] = 1.0 - std::exp (-1.0 / (p.accel[k] * fs));
            decelK[k] = 1.0 - std::exp (-1.0 / (p.decel[k] * fs));
            target[k] = p.speed == 1 ? p.slowHz[k] : p.speed == 2 ? p.fastHz[k] : 0.0;
        }
        const int lat = latency();
        for (int i = 0; i < n; ++i)
        {
            double band[dsp::Crossover::kMaxBands];
            split.process (shelf[0].process ((double) up0[i]), band);
            for (int k = 0; k < 2; ++k)
            {
                speed[k] = speed[k] < 0.0 ? target[k] : speed[k] + (target[k] > speed[k] ? accelK[k] : decelK[k]) * (target[k] - speed[k]);
                if (speed[k] < 1.0e-6)
                    speed[k] = 0.0;
                phase[k] += speed[k] / fs;
                phase[k] -= std::floor (phase[k]);
            }
            const double bal = balance.next(), nearness = near_.next(), ang = angle.next();
            const double high = std::min (1.0, 2.0 * bal), low = std::min (1.0, 2.0 * (1.0 - bal));
            const double hDop = 0.00045 * nearness * dop[0].next(), dDop = 0.00012 * nearness * dop[1].next();
            const double hAm = std::min (1.0, 0.6 * nearness * am[0].next()), dAm = std::min (1.0, 0.45 * nearness * am[1].next());
            line[0].write (band[1]);
            line[1].write (band[0]);
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                const double a = dsp::kTwoPi * (phase[0] + ang * c), b = dsp::kTwoPi * (-phase[1] + ang * c);
                const double h = line[0].read (std::max (0.0008, hDop + 0.00005) * fs + hDop * fs * std::sin (a))
                                 * (1.0 - hAm * (0.5 - 0.5 * std::cos (a)));
                const double d = line[1].read (0.0008 * fs + dDop * fs * std::sin (b)) * (1.0 - dAm * (0.5 - 0.5 * std::cos (b)));
                o[c] = 1.35 * (high * h + low * d);
            }
            line[0].advance();
            line[1].advance();

            const double cb = cab.next();
            for (int c = 0; c < 2; ++c)
            {
                double y = o[c];
                for (auto& f : body[c])
                    y = f.process (y);
                early[c].write (y);
                // short reflections inside and around the wooden box, different for the two sides
                static constexpr double tap[2][3] = { { 0.0021, 0.0047, 0.0083 }, { 0.0029, 0.0059, 0.0097 } };
                y += 0.32 * early[c].read (tap[c][0] * fs) - 0.22 * early[c].read (tap[c][1] * fs) + 0.14 * early[c].read (tap[c][2] * fs);
                early[c].advance();
                o[c] += cb * (0.85 * y - o[c]);
            }
            const double w = width.next(), mid = 0.5 * (o[0] + o[1]), side = 0.5 * w * (o[0] - o[1]);
            o[0] = mid + side;
            o[1] = mid - side;

            const double m = mix.next(), a = m * dsp::kPi * 0.5, trim = 1.0 - 0.11 * std::sin (2.0 * a);
            const double dry = std::cos (a) * trim, wet = m >= 1.0 ? 1.0 : std::sin (a) * trim;
            const double g = out.next();
            const double d0 = dryLine[0].process (dryL[i], lat), d1 = dryLine[1].process (dryR[i], lat);
            double yl = (m >= 1.0 ? 0.0 : dry * d0) + wet * o[0], yr = (m >= 1.0 ? 0.0 : dry * d1) + wet * o[1];
            if (p.mono)
                yl = yr = 0.5 * (yl + yr);
            yl *= g;
            yr *= g;
            if (! std::isfinite (yl) || ! std::isfinite (yr))
            {
                reset();
                yl = yr = 0.0;
            }
            l[i] = (float) std::clamp (yl, -32.0, 32.0);
            r[i] = (float) std::clamp (yr, -32.0, 32.0);
        }
    }

    double fs = 44100.0, phase[2] = {}, speed[2] = { -1.0, -1.0 }, lastTone = -1.0e9, lastXo = -1.0e9;
    bool snap = true;
    dsp::AlignedOversampler over;
    dsp::Crossover split;
    dsp::FractionalDelay line[2], early[2], dryLine[2];
    dsp::Biquad body[2][4], shelf[1];
    dsp::SmoothedParam gain, makeup, balance, near_, angle, width, cab, mix, out, dop[2], am[2];
};
} // namespace ofx::rotary
