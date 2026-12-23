// The eight single-control processors. All state is preallocated in prepare(). GPLv3.
#pragma once

#include "SingleKnobFXIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/TempoSync.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ofx::singleknobfx
{
struct Settings
{
    int type = 0;
    float knob = 0, resonance = 25, inputDb = 0, offset = 0;
    int rate = 0;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        static const double ms[kLines] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
        for (size_t i = 0; i < kLines; ++i)
        {
            len[i] = (int) (ms[i] * 0.001 * fs);
            line[i].assign ((size_t) len[i], 0.0);
            gain[i] = std::pow (10.0, -3.0 * (len[i] / fs) / 1.1); // RT60 = 1.1 s
        }
        lastType = -1;
        reset();
    }

    void reset()
    {
        for (size_t c = 0; c < 2; ++c)
        {
            for (auto* b : { &hs[c], &pk[c], &hp[c], &hp2[c], &ls[c], &tiltL[c], &tiltH[c], &f1[c], &f2[c], &lp[c], &subLp[c] })
                b->reset();
            dcX[c] = dcY[c] = 0.0;
            flip[c] = 1.0; sign[c] = false; env[c] = 0.0;
        }
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0);
        std::fill (pos.begin(), pos.end(), 0);
        std::fill (damp.begin(), damp.end(), 0.0);
        limGain = 1.0; grDb = 0.0; avgDb = -30.0; pumpG = 1.0;
    }

    void process (const Settings& s, const ofx::dsp::HostTempo& tempo, float* l, float* r, int n)
    {
        const bool snap = s.type != lastType;
        if (snap)
        {
            reset();
            lastType = s.type;
            ks = s.knob;
            phase = 0.0;
        }
        const double kSmooth = 1.0 - std::exp (-1.0 / (0.02 * fs));
        // Pump phase: lock to the host position when it is playing, otherwise free-run at the host tempo.
        const double beatsPerCycle = s.rate == 0 ? 1.0 : s.rate == 1 ? 0.5 : s.rate == 2 ? 2.0 : tempo.beatsPerBar();
        const double phInc = tempo.bpm / 60.0 / fs / beatsPerCycle;
        if (s.type == kTempoDucking && tempo.hasPpq && tempo.playing)
        {
            const double c = tempo.ppq / beatsPerCycle;
            phase = c - std::floor (c);
        }
        const double gSmooth = 1.0 - std::exp (-1.0 / (0.001 * fs));
        const double inGain = ofx::dsp::dbToGain (s.inputDb);
        const double aAtk = 1.0 - std::exp (-1.0 / (0.0003 * fs)), aRel = 1.0 - std::exp (-1.0 / (0.08 * fs));
        const double cAtk = 1.0 - std::exp (-1.0 / (0.015 * fs)), cRel = 1.0 - std::exp (-1.0 / (0.12 * fs));
        const double avgA = 1.0 - std::exp (-1.0 / (3.0 * fs));
        const double envA = std::exp (-1.0 / (0.02 * fs));

        for (int i = 0; i < n; ++i)
        {
            ks += kSmooth * (s.knob - ks);
            if (std::abs (ks - s.knob) < 1.0e-7) ks = s.knob;
            if ((i & 15) == 0)
                updateCoeffs (s, ks);
            const double a = ks / 10.0; // 0..1
            double x[2] = { l[i], r[i] };
            for (auto& v : x) if (! std::isfinite (v)) v = 0.0;
            double y[2] = { x[0], x[1] };

            switch (s.type)
            {
                case kTrebleBoost:
                    for (size_t c = 0; c < 2; ++c)
                    {
                        double v = pk[c].process (hs[c].process (x[c]));
                        const double h = hp2[c].process (hp[c].process (x[c]));
                        v += a * 0.8 * (h - std::tanh (4.0 * h) * 0.25);
                        y[c] = v;
                    }
                    break;
                case kSaturation:
                    if (a > 0.0)
                        for (size_t c = 0; c < 2; ++c)
                        {
                            const double g = 1.0 + 8.0 * a;
                            const double t = tiltH[c].process (tiltL[c].process (x[c]));
                            const double sat = (std::tanh (g * t + 0.15) - std::tanh (0.15)) / g;
                            const double w = sat - dcX[c] + 0.9995 * dcY[c]; // DC blocker on the added part
                            dcX[c] = sat;
                            dcY[c] = w;
                            y[c] = x[c] + a * (w * 1.5 - x[c]);
                        }
                    break;
                case kFilterSweep:
                {
                    const double p = (ks - 5.0) / 5.0;
                    const double w = std::clamp (std::abs (p) / 0.04, 0.0, 1.0);
                    if (w > 0.0)
                        for (size_t c = 0; c < 2; ++c)
                            y[c] = x[c] + w * (f2[c].process (f1[c].process (x[c])) - x[c]);
                    break;
                }
                case kLimiter:
                    if (ks > 0.0)
                    {
                        const double g = ofx::dsp::dbToGain (1.2 * ks);
                        const double ceil = 0.966;
                        const double pk0 = std::max (std::abs (x[0]), std::abs (x[1])) * g;
                        const double target = pk0 > ceil ? ceil / pk0 : 1.0;
                        limGain += (target - limGain) * (target < limGain ? aAtk : aRel);
                        for (size_t c = 0; c < 2; ++c)
                            y[c] = std::clamp (x[c] * g * limGain, -ceil, ceil);
                    }
                    break;
                case kLowBoost:
                    for (size_t c = 0; c < 2; ++c)
                    {
                        double v = ls[c].process (x[c]);
                        const double low = lp[c].process (x[c]);
                        v += a * 1.5 * (std::tanh (4.0 * low) * 0.25 - low); // harmonics of the lows
                        const bool s0 = low > 0.0005 ? true : (low < -0.0005 ? false : sign[c]);
                        if (s0 && ! sign[c]) flip[c] = -flip[c]; // octave-down flip-flop
                        sign[c] = s0;
                        env[c] = std::max (std::abs (low), envA * env[c]);
                        v += a * 0.8 * subLp[c].process (flip[c] * env[c]);
                        y[c] = v;
                    }
                    break;
                case kAutoCompressor:
                {
                    const double xi[2] = { x[0] * inGain, x[1] * inGain };
                    const double lvl = ofx::dsp::gainToDb (std::max (std::abs (xi[0]), std::abs (xi[1])));
                    if (lvl > -70.0) avgDb += avgA * (lvl - avgDb);
                    const double ratio = 1.0 + 5.0 * a;
                    const double over = lvl - (avgDb - 4.0);
                    const double target = over > 0.0 ? over * (1.0 - 1.0 / ratio) : 0.0;
                    grDb += (target - grDb) * (target > grDb ? cAtk : cRel);
                    const double g = ofx::dsp::dbToGain (-grDb + 3.5 * a);
                    y[0] = xi[0] * g; y[1] = xi[1] * g;
                    break;
                }
                case kTempoDucking:
                {
                    const double depth = 0.95 * a;
                    double ph = phase + s.offset / 100.0;
                    ph -= std::floor (ph);
                    const double q = 1.0 - ph;
                    pumpG += gSmooth * ((1.0 - depth * q * q * q) - pumpG);
                    y[0] = x[0] * pumpG; y[1] = x[1] * pumpG;
                    phase += phInc;
                    if (phase >= 1.0) phase -= 1.0;
                    break;
                }
                case kRoomReverb:
                    if (a > 0.0)
                    {
                        const double in = 0.5 * (x[0] + x[1]) * 0.35;
                        double out[kLines], v[kLines], sum = 0.0;
                        for (int k = 0; k < kLines; ++k)
                        {
                            out[k] = line[(size_t) k][(size_t) pos[(size_t) k]];
                            damp[(size_t) k] = 0.65 * out[k] + 0.35 * damp[(size_t) k];
                            v[k] = damp[(size_t) k] * gain[(size_t) k];
                            sum += v[k];
                        }
                        const double fb = sum * (2.0 / kLines);
                        double wl = 0.0, wr = 0.0;
                        for (int k = 0; k < kLines; ++k)
                        {
                            line[(size_t) k][(size_t) pos[(size_t) k]] = ofx::dsp::flushTiny (in * ((k & 2) ? -1.0 : 1.0) + v[k] - fb);
                            if (++pos[(size_t) k] >= len[(size_t) k]) pos[(size_t) k] = 0;
                            (k & 1 ? wr : wl) += out[k];
                        }
                        const double dryG = 1.0 - 0.25 * a, wetG = a * 1.4;
                        y[0] = x[0] * dryG + wl * wetG;
                        y[1] = x[1] * dryG + wr * wetG;
                    }
                    break;
                default: break;
            }
            l[i] = safe (y[0]);
            r[i] = safe (y[1]);
        }
    }

private:
    static constexpr int kLines = 8;
    static float safe (double v) noexcept { return std::isfinite (v) ? (float) std::clamp (v, -16.0, 16.0) : 0.0f; }

    void updateCoeffs (const Settings& s, double k)
    {
        using ofx::dsp::BiquadType;
        using ofx::dsp::makeBiquadCoeffs;
        const double top = 0.45 * fs;
        auto set = [] (std::array<ofx::dsp::Biquad, 2>& b, const ofx::dsp::BiquadCoeffs& c) { b[0].setCoeffs (c); b[1].setCoeffs (c); };
        switch (s.type)
        {
            case kTrebleBoost:
                set (hs, makeBiquadCoeffs (BiquadType::HighShelf, fs, 5000.0, 0.7, 0.6 * k));
                set (pk, makeBiquadCoeffs (BiquadType::Peak, fs, 3000.0, 0.8, 0.3 * k));
                set (hp, makeBiquadCoeffs (BiquadType::HighPass, fs, std::min (top, 4000.0), 0.7071));
                set (hp2, makeBiquadCoeffs (BiquadType::HighPass, fs, std::min (top, 4000.0), 0.7071));
                break;
            case kSaturation:
                set (tiltL, makeBiquadCoeffs (BiquadType::LowShelf, fs, 300.0, 0.7, 0.2 * k));
                set (tiltH, makeBiquadCoeffs (BiquadType::HighShelf, fs, 3000.0, 0.7, -0.2 * k));
                break;
            case kFilterSweep:
            {
                const double p = (k - 5.0) / 5.0;
                const double q = 0.7071 + s.resonance / 100.0 * 7.0;
                if (p < 0.0)
                {
                    const double fc = std::min (top, 20000.0 * std::pow (0.004, -p));
                    set (f1, makeBiquadCoeffs (BiquadType::LowPass, fs, fc, q));
                    set (f2, makeBiquadCoeffs (BiquadType::LowPass, fs, fc, 0.7071));
                }
                else
                {
                    const double fc = std::min (top, 20.0 * std::pow (400.0, p));
                    set (f1, makeBiquadCoeffs (BiquadType::HighPass, fs, fc, q));
                    set (f2, makeBiquadCoeffs (BiquadType::HighPass, fs, fc, 0.7071));
                }
                break;
            }
            case kLowBoost:
                set (ls, makeBiquadCoeffs (BiquadType::LowShelf, fs, 100.0, 0.7, 0.8 * k));
                set (lp, makeBiquadCoeffs (BiquadType::LowPass, fs, 120.0, 0.7071));
                set (subLp, makeBiquadCoeffs (BiquadType::LowPass, fs, 80.0, 0.7071));
                break;
            default: break;
        }
    }

    double fs = 44100.0, ks = 0.0, phase = 0.0;
    int lastType = -1;
    std::array<ofx::dsp::Biquad, 2> hs, pk, hp, hp2, ls, tiltL, tiltH, f1, f2, lp, subLp;
    double dcX[2] = {}, dcY[2] = {}, flip[2] = { 1, 1 }, env[2] = {};
    bool sign[2] = {};
    double limGain = 1.0, grDb = 0.0, avgDb = -30.0, pumpG = 1.0;
    std::array<std::vector<double>, kLines> line;
    std::array<int, kLines> len {}, pos {};
    std::array<double, kLines> gain {}, damp {};
};
} // namespace ofx::singleknobfx
