// OfficinaFX Rig Chain - the raw distortion and the sustaining fuzz (4x oversampled). GPLv3.
#pragma once

#include "DrivePedals.h"

namespace ofx::rigchain
{
/** Hard, dense clipping whose spectrum leans on one band (Focus) at the expense of the others, by as
    much as Amount says: at 0 it covers the whole range. */
class RawDistPedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        drive.set (450.0 * std::pow (10.0, (k[0] - 0.5) * 2.0));
        const double hz = knobValue (pedalInfo (RawDist).knobs[1], k[1]);
        focus.set (std::log2 (hz));
        amount.set (k[2]);
        level.set (dbGain (trimDb + makeUpDb (hz, k[2])) * levelLaw (k[3]));
    }

protected:
    void prepareVoice() override
    {
        focus.prepare (fs, 40.0);
        amount.prepare (fs);
        for (auto& v : voice)
            v.hp.set (fs, 150.0);
    }
    void resetVoice() override
    {
        focus.reset();
        amount.reset();
        shownFocus = shownAmount = -1.0;
        counter = 0;
        for (auto& v : voice)
        {
            v.hp.reset();
            for (auto* f : { &v.mid, &v.before, &v.after, &v.low, &v.high, &v.smooth })
                f->reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        if (c == 0)
        {
            const double f = focus.next(), a = amount.next();
            if (counter == 0 && (f != shownFocus || a != shownAmount))
                update (f, a);
            counter = (counter + 1) & 31;
        }
        auto& v = voice[c];
        double y = v.before.process (v.mid.process (v.hp.hp (x))) * g;
        y = juce::jlimit (-8.0, 8.0, y);
        const double y2 = y * y, y4 = y2 * y2;
        y /= std::sqrt (std::sqrt (std::sqrt (1.0 + y4 * y4))); // firm, with a very short knee
        return v.smooth.process (v.low.process (v.high.process (v.after.process (y))));
    }

private:
    /** Level given back for what the band takes away (measured), between the points of the table. */
    static double makeUpDb (double hz, double a) noexcept
    {
        static constexpr double focusAt[5] = { 300.0, 600.0, 1100.0, 2000.0, 4000.0 };
        static constexpr double db[5][4] = { { 8.0, 5.5, 3.2, 1.5 }, { 8.0, 7.2, 6.5, 6.8 }, { 8.0, 7.6, 7.8, 10.5 },
                                             { 8.0, 7.8, 9.1, 9.5 }, { 8.0, 7.9, 10.5, 7.4 } };
        int i = 0;
        while (i < 3 && hz > focusAt[i + 1])
            ++i;
        const double t = juce::jlimit (0.0, 1.0, std::log (hz / focusAt[i]) / std::log (focusAt[i + 1] / focusAt[i]));
        const double x = juce::jlimit (0.0, 1.0, a) * 100.0 / 35.0; // columns at 0, 35, 70, 100 %
        const int j = std::min (2, (int) x);
        const double u = std::min (1.0, j < 2 ? x - j : (a * 100.0 - 70.0) / 30.0);
        const double here = db[i][j] + u * (db[i][j + 1] - db[i][j]);
        const double there = db[i + 1][j] + u * (db[i + 1][j + 1] - db[i + 1][j]);
        return here + t * (there - here);
    }
    void update (double log2Focus, double a) noexcept
    {
        shownFocus = log2Focus;
        shownAmount = a;
        using dsp::BiquadType;
        const double hz = std::pow (2.0, log2Focus), edge = std::pow (2.0, 1.7);
        // wide open at Amount 0, in place at 100
        const double highPass = 20.0 * std::pow (hz / edge / 20.0, a), lowPass = 20000.0 * std::pow (std::min (20000.0, hz * edge) / 20000.0, a);
        const auto mid = dsp::makeBiquadCoeffs (BiquadType::Peak, fs, 800.0, 0.7, 3.0 * (1.0 - a));
        const auto before = dsp::makeBiquadCoeffs (BiquadType::Peak, fs, hz, 1.0, 10.0 * a);
        const auto after = dsp::makeBiquadCoeffs (BiquadType::Peak, fs, hz, 1.0, 9.0 * a);
        const auto high = dsp::makeBiquadCoeffs (BiquadType::HighPass, fs, highPass, 0.707);
        const auto low = dsp::makeBiquadCoeffs (BiquadType::LowPass, fs, lowPass, 0.707);
        const auto smooth = dsp::makeBiquadCoeffs (BiquadType::LowPass, fs, 4400.0 * std::pow (12000.0 / 4400.0, a), 0.6);
        for (auto& v : voice)
        {
            v.mid.setCoeffs (mid);
            v.before.setCoeffs (before);
            v.after.setCoeffs (after);
            v.high.setCoeffs (high);
            v.low.setCoeffs (low);
            v.smooth.setCoeffs (smooth);
        }
    }

    static constexpr double trimDb = -29.0;
    struct Voice
    {
        Pole hp;
        dsp::Biquad mid, before, after, low, high, smooth;
    } voice[2];
    Knob focus, amount;
    double shownFocus = -1.0, shownAmount = -1.0;
    int counter = 0;
};

/** Booster, two cascaded soft clipping stages and a passive style tone network whose two sides leave a
    dip in the middle: long, smooth sustain without a gate. Four sets of values. */
class SustainFuzzPedal : public DrivePedal
{
public:
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const int wanted = stepIndex (pedalInfo (SustainFuzz).knobs[2], k[2]);
        if (first)
            version = next = wanted;
        else
            next = wanted;
        first = false;
        drive.set (dbGain (-10.0 + 30.0 * k[0]));
        tone.set (k[1]);
        level.set (levelLaw (k[3]));
    }

protected:
    void prepareVoice() override
    {
        tone.prepare (fs);
        dipStep = 1.0 / (0.010 * fs);
    }
    void resetVoice() override
    {
        tone.reset();
        first = true;
        dip = 1.0;
        loaded = -1;
        for (auto& v : voice)
        {
            v.in.reset();
            for (int s = 0; s < 2; ++s)
            {
                v.stageIn[s].reset();
                v.stageOut[s].reset();
                v.clip[s].reset();
            }
            v.low.reset();
            v.high.reset();
        }
    }
    double shape (int c, double x, double g) noexcept override
    {
        if (c == 0)
        {
            // a new version: a short dip, the new values at the bottom of it
            if (next != version)
            {
                dip -= dipStep;
                if (dip <= 0.0)
                {
                    dip = 0.0;
                    version = next;
                }
            }
            else
                dip = std::min (1.0, dip + dipStep);
            if (version != loaded)
                load (version);
            t = tone.next();
        }
        const auto& set = sets[loaded];
        auto& v = voice[c];
        double y = v.in.hp (x) * g * set.boost;
        for (int s = 0; s < 2; ++s)
        {
            y = v.stageOut[s].lp (v.clip[s].process (v.stageIn[s].hp (y) * set.gain));
        }
        y = (1.0 - t) * v.low.lp (y) + t * v.high.hp (y);
        return y * set.recovery * dip;
    }

private:
    struct Set
    {
        double inHz, boost, gain, stageHighHz, stageLowHz, toneLowHz, toneHighHz, recovery;
    };
    // Delta '70, Aries '73, Classic '78, East '94
    static constexpr Set sets[4] = { { 40.0, 0.8, 13.0, 60.0, 5100.0, 400.0, 2540.0, 0.203 },
                                     { 70.0, 1.3, 18.0, 110.0, 1600.0, 224.0, 3590.0, 0.259 },
                                     { 50.0, 1.6, 22.0, 70.0, 2000.0, 356.0, 2015.0, 0.213 },
                                     { 80.0, 0.7, 14.0, 60.0, 1100.0, 200.0, 1800.0, 0.293 } };
    void load (int index) noexcept
    {
        loaded = index;
        const auto& set = sets[index];
        for (auto& v : voice)
        {
            v.in.set (fs, set.inHz);
            for (int s = 0; s < 2; ++s)
            {
                v.stageIn[s].set (fs, set.stageHighHz);
                v.stageOut[s].set (fs, set.stageLowHz);
            }
            v.low.set (fs, set.toneLowHz);
            v.high.set (fs, set.toneHighHz);
        }
    }

    struct Voice
    {
        Pole in, stageIn[2], stageOut[2], low, high;
        SoftClip clip[2];
    } voice[2];
    Knob tone;
    double t = 0.5, dip = 1.0, dipStep = 0.01;
    int version = 2, next = 2, loaded = -1;
    bool first = true;
};
} // namespace ofx::rigchain
