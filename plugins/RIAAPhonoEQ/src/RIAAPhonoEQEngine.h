// Officina RIAA Phono EQ - phono equalisation engine. GPLv3.
//
// Public standard: playback (de-emphasis) is H(s) = (1 + s*318us) / ((1 + s*3180us)(1 + s*75us)), normalised
// to 0 dB at 1 kHz. The IEC amendment adds a 20 Hz first-order high-pass (7950 us) to the playback curve.
// Record (pre-emphasis) is the exact digital inverse of the RIAA playback sections.
#pragma once

#include "RIAAPhonoEQIds.h"
#include "SatKit.h"

namespace ofx::riaaphonoeq
{
inline constexpr double kTau1 = 3180.0e-6, kTau2 = 318.0e-6, kTau3 = 75.0e-6, kTauIec = 7950.0e-6;

/** First-order digital high-pass via the bilinear transform pre-warped at its corner. */
struct HighPass1
{
    double b0 = 1.0, a1 = 0.0, x1 = 0.0, y1 = 0.0;
    void design (double hz, double fs) noexcept
    {
        const double k = std::tan (ofxsat::kPi * std::min (hz, 0.45 * fs) / fs);
        b0 = 1.0 / (1.0 + k);
        a1 = -(1.0 - k) / (1.0 + k);
    }
    void reset() noexcept { x1 = y1 = 0.0; }
    double process (double x) noexcept
    {
        const double y = b0 * (x - x1) - a1 * y1;
        x1 = x;
        y1 = std::abs (y) < 1.0e-18 ? 0.0 : y;
        return y;
    }
    std::complex<double> response (double hz, double fs) const noexcept
    {
        const std::complex<double> z1 = std::polar (1.0, -ofxsat::kTwoPi * hz / fs);
        return b0 * (1.0 - z1) / (1.0 + a1 * z1);
    }
};

class RiaaEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& c : ch)
        {
            c.pair.design (kTau2, kTau1, fs);
            c.pole.design (0.0, kTau3, fs);
            c.pairInv = c.pair;
            c.poleInv = c.pole;
            c.hp.design (1.0 / (ofxsat::kTwoPi * kTauIec), fs);
        }
        // normalise so that the playback response is exactly 0 dB at 1 kHz (digital response)
        const auto h = ch[0].pair.response (1000.0, fs) * ch[0].pole.response (1000.0, fs);
        norm = 1.0 / std::abs (h);
        reset();
        for (auto& g : smoothed)
            g = 1.0;
    }

    void reset() noexcept
    {
        for (auto& c : ch)
        {
            c.pair.reset();
            c.pole.reset();
            c.pairInv.reset();
            c.poleInv.reset();
            c.hp.reset();
        }
        wPlay = wRec = 0.0;
        wDry = 1.0;
        smoothed[0] = 1.0;
    }

    struct Params
    {
        int mode = kPlayback;
        int curve = kRiaa;
        double gainDb = 0.0;
        bool mono = false;
    };

    /** Magnitude (dB) of the selected curve at `hz` for the GUI and for tests, gain not included. */
    double responseDb (int mode, int curve, double hz) const noexcept
    {
        if (mode == kOff)
            return 0.0;
        const auto& c = ch[0];
        std::complex<double> h = c.pair.response (hz, fs) * c.pole.response (hz, fs) * norm;
        if (mode == kPlayback)
        {
            if (curve == kRiaaIec)
                h *= c.hp.response (hz, fs);
            return 20.0 * std::log10 (std::max (1.0e-12, std::abs (h)));
        }
        return -20.0 * std::log10 (std::max (1.0e-12, std::abs (h)));
    }

    void process (float* left, float* right, int n, const Params& p) noexcept
    {
        const double targetPlay = p.mode == kPlayback ? 1.0 : 0.0;
        const double targetRec = p.mode == kRecord ? 1.0 : 0.0;
        const double targetDry = p.mode == kOff ? 1.0 : 0.0;
        const double step = 1.0 / std::max (1.0, 0.005 * fs); // 5 ms crossfade between modes
        const double gTarget = ofx::dsp::dbToGain (p.gainDb);
        const bool iec = p.curve == kRiaaIec;
        const int channels = p.mono ? 1 : 2;

        for (int i = 0; i < n; ++i)
        {
            wPlay += std::clamp (targetPlay - wPlay, -step, step);
            wRec += std::clamp (targetRec - wRec, -step, step);
            wDry += std::clamp (targetDry - wDry, -step, step);
            smoothed[0] += (gTarget - smoothed[0]) * 0.002;
            const double g = smoothed[0];

            double in[2] = { ofxsat::finiteOrZero (left[i]), ofxsat::finiteOrZero (right[i]) };
            if (p.mono)
                in[0] = in[1] = 0.5 * (in[0] + in[1]);

            double out[2];
            for (int c = 0; c < channels; ++c)
            {
                auto& s = ch[(size_t) c];
                const double x = in[c];
                const double lp = s.pole.process (s.pair.process (x)) * norm;
                const double playback = iec ? s.hp.process (lp) : (s.hp.process (lp), lp);
                const double record = s.poleInv.processInverse (s.pairInv.processInverse (x)) / norm;
                out[c] = ofxsat::safetyClip ((wPlay * playback + wRec * record + wDry * x) * g);
            }
            if (p.mono)
                out[1] = out[0];
            left[i] = (float) out[0];
            right[i] = (float) out[1];
        }
    }

private:
    struct Chan
    {
        ofxsat::Matched1 pair, pole, pairInv, poleInv;
        HighPass1 hp;
    };

    double fs = 44100.0, norm = 1.0;
    double wPlay = 0.0, wRec = 0.0, wDry = 1.0;
    double smoothed[1] = { 1.0 };
    Chan ch[2];
};
} // namespace ofx::riaaphonoeq
