// OfficinaFX Rig Chain - treble booster with a choice of transistor. GPLv3.
#pragma once

#include "DrivePedals.h"
#include "DynPedals2.h"

namespace ofx::rigchain
{
/** A high-pass set by Range, one transistor stage and its output coupling, at 4x. "Standard" is one
    clipper; the other types share a structure with their own corner, gain, curve, bias and top end.
    A change of type is cross faded. */
class TrebleBoosterPedal : public DrivePedal
{
public:
    enum Type { Standard = 0, Oc44, Oc71, Bc108, Jfet, Mosfet, kNumTypes };

    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (TrebleBooster);
        drive.set (dbGain (6.0 + 24.0 * k[0]));
        level.set (dbGain (-4.5) * levelLaw (k[2]));
        const int wanted = stepIndex (info.knobs[3], k[3]);
        if (first)
        {
            stage[0].type = stage[1].type = wanted;
            first = false;
            lastTone = -1.0f;
        }
        else if (wanted != stage[current].type && fade[0] >= 1.0 && fade[1] >= 1.0)
        {
            current = 1 - current;
            stage[current] = {};
            stage[current].type = wanted;
            fade[0] = fade[1] = 0.0;
            lastTone = -1.0f;
        }
        if (k[1] != lastTone)
        {
            lastTone = k[1];
            const double corner = 1500.0 * std::pow (200.0 / 1500.0, k[1]);
            for (auto& s : stage)
                tune (s, corner);
        }
    }

protected:
    void prepareVoice() override { fadeStep = 1.0 / (0.020 * fs); }
    void resetVoice() override
    {
        for (auto& s : stage)
            s = {};
        fade[0] = fade[1] = 1.0;
        current = 0;
        first = true;
    }
    double shape (int c, double x, double g) noexcept override
    {
        const double y = run (stage[current], c, x, g);
        if (fade[c] >= 1.0)
            return y;
        const double old = run (stage[1 - current], c, x, g), t = fade[c];
        fade[c] = std::min (1.0, t + fadeStep);
        return old + t * (y - old);
    }

private:
    static constexpr double kBc108Rest = 0.065;
    static constexpr double kJfetCeiling = 0.4;

    struct Model
    {
        double corner;  ///< times the corner of Range
        double gainDb;  ///< against the Standard gain
        double top;     ///< low-pass after the stage, Hz
        double bodyDb;  ///< bell in the low mids
        double sag;     ///< how far the operating point moves with the level
        double makeup;  ///< dB, for equal loudness
    };
    static constexpr Model kModels[kNumTypes] = {
        { 1.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
        { 1.3, 0.0, 9000.0, 0.0, 0.35, 3.35 }, // OC44
        { 0.9, -5.0, 4500.0, 2.5, 0.25, 4.9 }, // OC71
        { 1.8, 4.0, 15000.0, 0.0, 0.05, -0.8 },  // BC108
        { 1.0, 0.0, 0.0, 0.0, 0.0, 1.8 },       // JFET
        { 0.7, 2.0, 16000.0, 2.0, 0.0, -6.5 },   // MOSFET
    };

    struct Channel
    {
        Pole hp, deeper, top;
        dsp::Biquad body;
        Follower bias;
    };
    struct Stage
    {
        int type = Standard;
        double gain = 1.0, makeup = 1.0;
        Channel ch[2];
    };

    void tune (Stage& s, double corner) noexcept
    {
        const auto& m = kModels[s.type];
        s.gain = dbGain (m.gainDb);
        s.makeup = dbGain (m.makeup);
        for (auto& c : s.ch)
        {
            c.hp.set (fs, corner * m.corner);
            c.deeper.set (fs, 0.5 * corner);
            c.top.set (fs, m.top > 0.0 ? m.top : 0.45 * fs);
            c.body.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::Peak, fs, 320.0, 0.8, m.bodyDb));
            c.bias.set (fs, 0.008, 0.100);
        }
    }

    double run (Stage& s, int channel, double x, double g) noexcept
    {
        auto& c = s.ch[channel];
        if (s.type == Standard)
        {
            const double y = c.hp.hp (x) * g, lim = y >= 0.0 ? 0.5 : 0.35;
            return lim * std::tanh (y / lim);
        }
        const auto& m = kModels[s.type];
        double u = c.hp.hp (x);
        if (s.type == Jfet)
            u = c.deeper.hp (u);
        if (m.bodyDb != 0.0)
            u = c.body.process (u);
        u *= g * s.gain;
        double offset = s.type == Bc108 ? kBc108Rest : 0.0; // a single early silicon stage sits off centre
        if (m.sag > 0.0)
            offset += m.sag * std::min (0.6, c.bias.next (std::abs (u)));
        double y = curve (s.type, u + offset) - curve (s.type, offset);
        if (m.top > 0.0)
            y = c.top.lp (y);
        return y * s.makeup;
    }

    static double curve (int type, double u) noexcept
    {
        switch (type)
        {
            case Oc44: // soft and early on one side, firmer on the other
                if (u >= 0.0)
                    return u / (1.0 + u / 0.62);
                return 0.34 * std::tanh (u / 0.34);
            case Oc71:
                if (u >= 0.0)
                    return u / (1.0 + u / 0.42);
                return 0.26 * std::tanh (u / 0.26);
            case Bc108: // straight up to a quick edge
            {
                const double lim = u >= 0.0 ? 0.5 : 0.44, z = u / lim, z2 = z * z, z4 = z2 * z2;
                return u / std::sqrt (std::sqrt (std::sqrt (1.0 + z4 * z4)));
            }
            case Jfet: // a square law term that fades into a high ceiling
            {
                constexpr double c = 0.32, t = 0.30950692121263845; // tanh (c)
                return kJfetCeiling * (std::tanh (u / kJfetCeiling + c) - t) / (1.0 - t * t); // soft, and low enough for the output
            }
            default: // MOSFET: late, symmetric and rounded
            {
                const double z = u / 0.95, z2 = z * z;
                return u / std::sqrt (std::sqrt (1.0 + z2 * z2));
            }
        }
    }

    Stage stage[2];
    double fade[2] = { 1.0, 1.0 }, fadeStep = 0.001;
    int current = 0;
    bool first = true;
};
} // namespace ofx::rigchain
