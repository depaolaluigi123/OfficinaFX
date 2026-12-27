// OfficinaFX Rig Chain - tube overdrive with a choice of tube. GPLv3.
#pragma once

#include "Clippers.h"
#include "DrivePedals.h"
#include "DynPedals2.h"

namespace ofx::rigchain
{
/** A clean gain stage with a soft limit pushes a triode at a low plate voltage (grid conduction on one
    side, cut-off on the other), then a second, gentler half; two shelves. Full range, no mid hump.
    A change of tube is cross faded. */
class TubeDrivePedal : public DrivePedal
{
public:
    static constexpr int kNumTypes = 6; ///< 12AX7, 12AT7, 12AY7, 12AU7, 5751, 6SN7

    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (TubeDrive);
        const int wanted = stepIndex (info.knobs[5], k[5]);
        const double bias = 2.0 * k[3] - 1.0; // -1 cold, 0 centred, +1 hot
        cold.set (std::max (0.0, -bias));
        hot.set (std::max (0.0, bias));
        drive.set (dbGain (10.0 + 40.0 * k[0]));
        level.set (dbGain (-12.0) * levelLaw (k[4]));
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
        }
        if (k[1] != shownBass || k[2] != shownTreble || lastTone < 0.0f)
        {
            lastTone = 0.0f;
            shownBass = k[1];
            shownTreble = k[2];
            const auto low = dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 100.0, 0.7, knobValue (info.knobs[1], k[1]));
            const auto high = dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 2500.0, 0.7, knobValue (info.knobs[2], k[2]));
            for (int c = 0; c < 2; ++c)
            {
                bassShelf[c].setCoeffs (low);
                trebleShelf[c].setCoeffs (high);
            }
        }
    }

protected:
    void prepareVoice() override
    {
        fadeStep = 1.0 / (0.020 * fs);
        cold.prepare (fs);
        hot.prepare (fs);
    }
    void resetVoice() override
    {
        for (auto& s : stage)
            s = {};
        for (int c = 0; c < 2; ++c)
        {
            bassShelf[c].reset();
            trebleShelf[c].reset();
        }
        cold.reset();
        hot.reset();
        fade[0] = fade[1] = 1.0;
        current = 0;
        first = true;
    }
    double shape (int c, double x, double g) noexcept override
    {
        if (c == 0)
        {
            colder = cold.next();
            hotter = hot.next();
        }
        double y = run (stage[current], c, x, g);
        if (fade[c] < 1.0)
        {
            const double old = run (stage[1 - current], c, x, g), t = fade[c];
            fade[c] = std::min (1.0, t + fadeStep);
            y = old + t * (y - old);
        }
        // at 0 dB a shelf changes nothing
        if (shownBass != 0.5f)
            y = bassShelf[c].process (y);
        if (shownTreble != 0.5f)
            y = trebleShelf[c].process (y);
        return y;
    }

private:
    struct Model
    {
        double gain;           ///< of the stage that pushes, against the first tube
        double up, down, hard; ///< grid conduction side, cut-off side, sharpness of the edge
        double capHz;          ///< roll-off of the input capacitance
        double sag, release;   ///< slow bias shift by grid current
        double second;         ///< gain into the second half
        double coupling;       ///< high-pass between the halves, Hz
        double lowDb, highDb;  ///< its own colour: shelves at 150 Hz and 3 kHz
        double makeup;         ///< dB, for equal loudness
    };
    static constexpr Model kModels[kNumTypes] = {
        { 1.00, 0.80, 1.10, 0.20, 14000.0, 0.35, 0.050, 1.1, 25.0, 0.0, 0.0, -3.2 },  // 12AX7
        { 0.75, 0.75, 0.90, 0.08, 11000.0, 0.20, 0.025, 1.2, 50.0, -1.9, 2.6, -1.7 }, // 12AT7
        { 0.42, 1.20, 1.50, 0.00, 20000.0, 0.20, 0.060, 0.9, 20.0, 0.0, 3.5, -1.9 }, // 12AY7
        { 0.20, 1.70, 1.80, 0.00, 9000.0, 0.10, 0.080, 0.7, 20.0, 1.0, -2.5, 3.4 },  // 12AU7
        { 0.70, 0.95, 1.15, 0.05, 9500.0, 0.25, 0.050, 1.0, 25.0, 0.0, -2.0, -2.8 },  // 5751
        { 0.30, 2.10, 1.20, 0.00, 12000.0, 0.10, 0.070, 0.8, 12.0, 4.0, -1.0, -0.8 }, // 6SN7
    };

    struct Channel
    {
        Pole in, cap, coupling, top;
        dsp::Biquad low, high;
        Follower bias;
        Clipper first;
    };
    struct Stage
    {
        int type = 0;
        double makeup = 1.0, rest = 0.0; ///< rest: the second half with no signal
        Channel ch[2];
    };

    void tune (Stage& s) noexcept
    {
        const auto& m = kModels[s.type];
        s.makeup = dbGain (m.makeup);
        const ClipCurve half { 1.6 * m.up, 1.6 * m.down, 0.0, false };
        s.rest = half (0.3 * half.up);
        for (auto& c : s.ch)
        {
            c.in.set (fs, 25.0);
            c.cap.set (fs, m.capHz);
            c.coupling.set (fs, m.coupling);
            c.top.set (fs, 8500.0);
            c.low.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 150.0, 0.7, m.lowDb));
            c.high.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighShelf, fs, 3000.0, 0.7, m.highDb));
            c.bias.set (fs, 0.006, m.release);
        }
    }

    double run (Stage& s, int channel, double x, double g) noexcept
    {
        const auto& m = kModels[s.type];
        auto& c = s.ch[channel];
        // the clean gain stage, limited softly by its supply
        static constexpr ClipCurve supply { 3.5, 3.5, 0.0, false };
        double u = supply (c.in.hp (x) * g * m.gain * (1.0 + 0.6 * hotter));
        u = c.cap.lp (u);
        // a cold triode sits near cut-off (and crosses over), a hot one near grid conduction
        if (colder > 0.0)
        {
            const double dead = 0.3 * colder * colder;
            u = u > dead ? u - dead : u < -dead ? u + dead : 0.0;
        }
        const ClipCurve triode { m.up, m.down, m.hard, false };
        const double offset = -0.45 * m.down + 1.0 * m.up * hotter - 0.5 * m.down * colder
                              - m.sag * std::min (0.7, c.bias.next (std::max (0.0, u)));
        double y = c.first.next (triode, u + offset) - triode (offset);
        y = c.coupling.hp (y);
        const ClipCurve half { 1.6 * m.up, 1.6 * m.down, 0.0, false };
        // off centre the same way: the two halves do not cancel
        y = half (y * m.second + 0.3 * half.up) - s.rest;
        if (m.lowDb != 0.0)
            y = c.low.process (y);
        if (m.highDb != 0.0)
            y = c.high.process (y);
        return c.top.lp (y) * s.makeup;
    }

    Stage stage[2];
    dsp::Biquad bassShelf[2], trebleShelf[2];
    Knob cold, hot;
    double fade[2] = { 1.0, 1.0 }, fadeStep = 0.001, colder = 0.0, hotter = 0.0;
    float shownBass = -1.0f, shownTreble = -1.0f;
    int current = 0;
    bool first = true;
};
} // namespace ofx::rigchain
