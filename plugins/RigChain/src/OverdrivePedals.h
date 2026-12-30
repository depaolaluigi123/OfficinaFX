// OfficinaFX Rig Chain - the transparent and the raw overdrive (4x oversampled). GPLv3.
#pragma once

#include "DrivePedals.h"

namespace ofx::rigchain
{
/** Harmonics added around a clean signal that is always there: the clean path keeps the full range,
    the driven one has a low, rounded and slightly uneven ceiling. */
class ClearDrivePedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (dbGain (6.0 + 30.0 * k[0]));
        amount.set (k[0]);
        level.set (dbGain (trimDb + trimSlope * k[0]) * levelLaw (k[2]));
        if (k[1] != lastTone)
        {
            lastTone = k[1];
            const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 700.0, 0.707, 24.0 * (k[1] - 0.5));
            for (auto& v : voice)
                v.treble.setCoeffs (c);
        }
    }

protected:
    void prepareVoice() override
    {
        amount.prepare (fs);
        using dsp::BiquadType;
        for (auto& v : voice)
        {
            // what goes into the clipper has less low and more middle; the inverse follows it, so a
            // signal below the ceiling stays flat and the middle is only the first to distort
            v.cut.setCoeffs (dsp::makeBiquadCoeffs (BiquadType::LowShelf, fs, 120.0, 0.707, -9.0));
            v.bump.setCoeffs (dsp::makeBiquadCoeffs (BiquadType::Peak, fs, 1000.0, 0.6, 6.0));
            v.unbump.setCoeffs (dsp::makeBiquadCoeffs (BiquadType::Peak, fs, 1000.0, 0.6, -6.0));
            v.restore.setCoeffs (dsp::makeBiquadCoeffs (BiquadType::LowShelf, fs, 120.0, 0.707, 9.0));
            v.smooth.set (fs, 7000.0);
        }
    }
    void resetVoice() override
    {
        amount.reset();
        for (auto& v : voice)
        {
            v.cut.reset();
            v.bump.reset();
            v.unbump.reset();
            v.restore.reset();
            v.smooth.reset();
            v.treble.reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        if (c == 0)
            current = amount.next();
        auto& v = voice[c];
        const double ceiling = 0.015 + 0.025 * current;
        const double d = v.bump.process (v.cut.process (x)) * g;
        const double limit = d >= 0.0 ? ceiling : 0.8 * ceiling;
        const double r = d / limit;
        const double clipped = d / std::sqrt (1.0 + r * r);
        const double driven = v.smooth.lp (v.restore.process (v.unbump.process (clipped)));
        return v.treble.process ((1.0 - 0.35 * current) * x + (0.15 + 0.6 * current) * driven);
    }

private:
    static constexpr double trimDb = 0.0, trimSlope = 2.0;
    struct Voice
    {
        dsp::Biquad cut, bump, unbump, restore, treble;
        Pole smooth;
    } voice[2];
    Knob amount;
    double current = 0.35;
};

/** x / (1 + |x|), a lower and softer knee than SoftClip, anti aliased in the same way. */
struct SoftKnee
{
    double last = 0.0, integral = 0.0;
    void reset() noexcept { last = integral = 0.0; }
    double process (double x) noexcept
    {
        const double next = std::abs (x) - std::log1p (std::abs (x)), step = x - last;
        const double middle = 0.5 * (x + last);
        const double y = std::abs (step) > 1.0e-6 ? (next - integral) / step : middle / (1.0 + std::abs (middle));
        last = x;
        integral = next;
        return y;
    }
};

/** Mid forward and grainy: the highs are driven much harder than the lows and added to the input, then
    the Tone knob moves an emphasised band with everything else held back. Two voices. */
class RawDrivePedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (dbGain (21.0 + 20.0 * k[0]));
        tone.set (k[1]);
        bright.set (stepIndex (pedalInfo (RawDrive).knobs[2], k[2]) == 1 ? 1.0 : 0.0);
        level.set (dbGain (trimDb) * levelLaw (k[3]));
    }

    /** Centre of the emphasised band for the Tone knob: 500 Hz, 1.2 kHz, 3.8 kHz. */
    static double centreHz (double t) noexcept
    {
        return t < 0.5 ? 500.0 * std::pow (2.4, 2.0 * t) : 1200.0 * std::pow (3800.0 / 1200.0, 2.0 * t - 1.0);
    }

protected:
    void prepareVoice() override
    {
        tone.prepare (fs);
        bright.prepare (fs);
        for (auto& v : voice)
        {
            v.in.set (fs, 20.0);
            v.split.set (fs, 720.0);
        }
    }
    void resetVoice() override
    {
        tone.reset();
        bright.reset();
        shownTone = shownVoice = -1.0;
        counter = 0;
        for (auto& v : voice)
        {
            v.in.reset();
            v.split.reset();
            v.soft.reset();
            v.hard.reset();
            for (auto* f : { &v.peak, &v.low, &v.high, &v.body, &v.presence })
                f->reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        if (c == 0)
        {
            const double t = tone.next();
            blend = bright.next();
            if (counter == 0 && (t != shownTone || blend != shownVoice))
                update (t, blend);
            counter = (counter + 1) & 31;
        }
        auto& v = voice[c];
        const double in = v.in.hp (x);
        constexpr double ceiling = 0.24;
        const double d = v.split.hp (in) * g / ceiling;
        // two knees, both without most of their aliases (mean of the curve since the last sample)
        const double soft = v.soft.process (d), hard = v.hard.process (d);
        // the softer knee is also lower: it is brought up to the level of the harder one
        double y = in + ceiling * ((1.0 - blend) * 1.15 * soft + blend * hard);
        y = v.low.process (v.high.process (v.peak.process (y)));
        y = v.presence.process (v.body.process (y));
        return y * (1.0 + blend * (brightGain - 1.0));
    }

private:
    void update (double t, double b) noexcept
    {
        shownTone = t;
        shownVoice = b;
        // the bright voice loses more level towards the dark end of the Tone knob
        brightGain = brightTrim * dbGain (1.8 * (1.0 - t));
        using dsp::BiquadType;
        const auto peak = dsp::makeBiquadCoeffs (BiquadType::Peak, fs, centreHz (t), 0.9, 9.0 + 1.5 * b);
        const auto high = dsp::makeBiquadCoeffs (BiquadType::HighPass, fs, 120.0 * std::pow (2.5, t) * (1.0 + 0.25 * b), 0.707);
        const auto low = dsp::makeBiquadCoeffs (BiquadType::LowPass, fs, 2500.0 * std::pow (3.6, t) * (2.0 / 3.0 + b / 3.0), 0.707);
        const auto body = dsp::makeBiquadCoeffs (BiquadType::Peak, fs, 300.0, 0.8, 1.5 * (1.0 - b));
        const auto presence = dsp::makeBiquadCoeffs (BiquadType::Peak, fs, 3000.0, 1.0, 3.0 * b);
        for (auto& v : voice)
        {
            v.peak.setCoeffs (peak);
            v.high.setCoeffs (high);
            v.low.setCoeffs (low);
            v.body.setCoeffs (body);
            v.presence.setCoeffs (presence);
        }
    }

    static constexpr double trimDb = -9.0, brightTrim = 0.9;
    struct Voice
    {
        Pole in, split;
        SoftKnee soft;
        SoftClip hard;
        dsp::Biquad peak, low, high, body, presence;
    } voice[2];
    Knob tone, bright;
    double blend = 0.0, shownTone = -1.0, shownVoice = -1.0, brightGain = 0.9;
    int counter = 0;
};
} // namespace ofx::rigchain
