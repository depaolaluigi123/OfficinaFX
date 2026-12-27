// OfficinaFX Rig Chain - two transistor fuzz with a choice of transistor. GPLv3.
#pragma once

#include "Clippers.h"
#include "DrivePedals.h"
#include "DynPedals2.h"

namespace ofx::rigchain
{
/** Input corner, two asymmetric stages (three for one type) whose operating point moves with the level,
    output roll-off, tone. A change of type is cross faded. */
class TransistorFuzzPedal : public DrivePedal
{
public:
    static constexpr int kNumTypes = 6; ///< AC128, NKT275, OC75, BC108, BC109, 2N3904

    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (TransistorFuzz);
        const int wanted = stepIndex (info.knobs[4], k[4]);
        const double bias = 2.0 * k[1] - 1.0; // -1 starved, 0 right, +1 towards saturation
        starve.set (std::max (0.0, -bias));
        full.set (std::max (0.0, bias));
        drive.set (std::pow (10.0, (k[0] - 0.5) * 1.6));
        level.set (dbGain (-14.0) * levelLaw (k[3]));
        if (first)
        {
            stage[0].type = stage[1].type = wanted;
            first = false;
            lastTone = -1.0f;
            for (auto& s : stage)
                tune (s);
        }
        else if (wanted != stage[current].type && fade[0] >= 1.0 && fade[1] >= 1.0)
        {
            current = 1 - current;
            stage[current] = {};
            stage[current].type = wanted;
            tune (stage[current]);
            fade[0] = fade[1] = 0.0;
            lastTone = -1.0f;
        }
        if (k[2] != lastTone)
        {
            lastTone = k[2];
            const double hz = 3000.0 * std::pow (2.0, (k[2] - 0.5) * 4.0);
            for (auto& s : stage)
                for (auto& c : s.ch)
                    c.tone.set (fs, hz);
        }
    }

protected:
    void prepareVoice() override
    {
        fadeStep = 1.0 / (0.020 * fs);
        starve.prepare (fs);
        full.prepare (fs);
    }
    void resetVoice() override
    {
        for (auto& s : stage)
            s = {};
        starve.reset();
        full.reset();
        fade[0] = fade[1] = 1.0;
        current = 0;
        first = true;
    }
    double shape (int c, double x, double g) noexcept override
    {
        if (c == 0)
        {
            starved = starve.next();
            fuller = full.next();
        }
        const double y = run (stage[current], c, x, g);
        if (fade[c] >= 1.0)
            return y;
        const double old = run (stage[1 - current], c, x, g), t = fade[c];
        fade[c] = std::min (1.0, t + fadeStep);
        return old + t * (y - old);
    }

private:
    struct Model
    {
        double inHz, midHz, midDb;  ///< input impedance corner, bell before the stages
        double g1, g2, g3;          ///< stage gains (g3 = 0: two stages)
        ClipCurve curve;
        double sag, release;        ///< bias shift with the level and its time
        double betweenHp, betweenLp, top;
        double gate;                ///< level below which the tail closes
        double makeup;              ///< dB, for equal loudness
    };
    static constexpr Model kModels[kNumTypes] = {
        { 60.0, 500.0, 2.0, 5.0, 5.0, 0.0, { 1.0, 0.7, 0.0, true }, 0.35, 0.100, 40.0, 5000.0, 6000.0, 0.0, 0.0 },      // AC128
        { 25.0, 250.0, 3.0, 3.5, 3.5, 0.0, { 1.0, 0.85, 0.0, true }, 0.20, 0.160, 25.0, 3800.0, 4800.0, 0.0, 0.4 },     // NKT275
        { 160.0, 900.0, 9.0, 5.0, 6.0, 3.0, { 0.9, 0.5, 0.25, true }, 0.30, 0.060, 220.0, 6000.0, 5200.0, 0.0015, 0.8 }, // OC75
        { 90.0, 1500.0, 3.0, 9.0, 9.0, 0.0, { 1.0, 0.85, 0.6, false }, 0.10, 0.050, 60.0, 8000.0, 10000.0, 0.0, -5.3 },  // BC108
        { 190.0, 2500.0, 3.0, 25.0, 14.0, 0.0, { 1.0, 0.9, 0.9, false }, 0.02, 0.040, 150.0, 11000.0, 16000.0, 0.0, -5.6 }, // BC109
        { 80.0, 700.0, 0.0, 16.0, 12.0, 0.0, { 1.0, 1.0, 0.35, false }, 0.0, 0.050, 50.0, 7000.0, 8000.0, 0.0, -6.1 },   // 2N3904
    };

    struct Channel
    {
        Pole in, between, betweenTop, top, tone;
        dsp::Biquad mid;
        Follower level, bias;
        Clipper first, second, third;
    };
    struct Stage
    {
        int type = 0;
        double makeup = 1.0;
        Channel ch[2];
    };

    void tune (Stage& s) noexcept
    {
        const auto& m = kModels[s.type];
        s.makeup = dbGain (m.makeup);
        for (auto& c : s.ch)
        {
            c.in.set (fs, m.inHz);
            c.between.set (fs, m.betweenHp);
            c.betweenTop.set (fs, m.betweenLp);
            c.top.set (fs, m.top);
            c.mid.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, m.midHz, 0.8, m.midDb));
            c.level.set (fs, 0.001, 0.030);
            c.bias.set (fs, 0.008, m.release);
        }
    }

    double run (Stage& s, int channel, double x, double g) noexcept
    {
        const auto& m = kModels[s.type];
        auto& c = s.ch[channel];
        double u = c.in.hp (x);
        const double env = c.level.next (std::abs (u));
        if (m.midDb != 0.0)
            u = c.mid.process (u);
        // a starved transistor shuts the tail and passes nothing around zero
        const double threshold = m.gate + 0.0004 + 0.05 * starved * starved;
        const double e2 = env * env;
        u *= e2 / (e2 + threshold * threshold) * g * m.g1 * (1.0 + 0.8 * fuller);
        if (starved > 0.0)
        {
            const double dead = 0.7 * starved;
            u = u > dead ? u - dead : u < -dead ? u + dead : 0.0;
        }
        // the gradual curves alias little at this rate and are not worth their logarithm
        const auto clip = [&m] (Clipper& clipper, double v)
        { return m.curve.gradual ? m.curve (v) : clipper.next (m.curve, v); };
        double y = clip (c.first, u);
        y = c.betweenTop.lp (c.between.hp (y));
        const double offset = m.sag * std::min (0.6, c.bias.next (std::abs (y))) * (1.0 - fuller);
        y = clip (c.second, y * m.g2 * (1.0 + fuller) + offset);
        if (offset != 0.0)
            y -= m.curve (offset);
        if (m.g3 > 0.0)
            y = clip (c.third, c.betweenTop.lp (y) * m.g3);
        return c.tone.lp (c.top.lp (y)) * s.makeup;
    }

    Stage stage[2];
    Knob starve, full;
    double fade[2] = { 1.0, 1.0 }, fadeStep = 0.001, starved = 0.0, fuller = 0.0;
    int current = 0;
    bool first = true;
};
} // namespace ofx::rigchain
