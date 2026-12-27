// OfficinaFX Rig Chain - the guitar and bass equalisers with sliders. GPLv3.
#pragma once

#include "Pedal.h"

#include <ofx/dsp/EqKit.h>

namespace ofx::rigchain
{
/** Up to ten bells that match the analogue curve, then an output level. Gains, frequencies and widths
    glide; while everything is at 0 dB the signal is left untouched. */
class SliderEqPedal : public Pedal
{
public:
    explicit SliderEqPedal (bool forBass) : bass (forBass) {}

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        follow = 1.0 - std::exp (-(double) kChunk / (0.012 * fs));
        level.prepare (fs);
        reset();
    }

    void reset() override
    {
        for (auto& band : bands)
            band = {};
        level.reset();
        counter = 0;
        first = true;
        lastLevel = 0.0;
        levelGain = 1.0;
    }

    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto s = eq::read (bass, k);
        for (int b = 0; b < eq::kBands; ++b)
        {
            auto& band = bands[b];
            const bool used = b < s.bands;
            band.target.gain = s.gain[b];
            if (used)
            {
                band.target.logHz = std::log (std::min (s.hz[b], 0.45 * fs));
                band.target.logQ = std::log (eq::bandQ (s.hz, s.bands, b));
            }
            if (first)
            {
                band.now = band.target;
                design (band);
                band.active = band.now.gain != 0.0;
            }
        }
        level.set (s.level);
        first = false;
    }

    void process (float* l, float* r, int n) override
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n;)
        {
            if (counter == 0)
                glide();
            const int at = counter;
            const int m = std::min (n - i, kChunk - counter);
            counter = (counter + m) % kChunk;
            for (int j = i; j < i + m; ++j)
            {
                const double db = level.next();
                if (db != lastLevel)
                {
                    lastLevel = db;
                    levelGain = dbGain (db);
                }
                bool flat = db == 0.0;
                for (const auto& band : bands)
                    flat = flat && ! band.active;
                if (flat)
                    continue;
                // between two designs the coefficients move in a straight line (which stays stable)
                const double t = (double) (at + j - i + 1) / kChunk;
                double x2[2] = { io[0][j], io[1][j] };
                for (auto& band : bands)
                {
                    if (! band.active)
                        continue;
                    eqkit::Bq q = band.coeffs;
                    if (band.ramping)
                    {
                        q.b0 = band.from.b0 + t * (q.b0 - band.from.b0);
                        q.b1 = band.from.b1 + t * (q.b1 - band.from.b1);
                        q.b2 = band.from.b2 + t * (q.b2 - band.from.b2);
                        q.a1 = band.from.a1 + t * (q.a1 - band.from.a1);
                        q.a2 = band.from.a2 + t * (q.a2 - band.from.a2);
                    }
                    for (int c = 0; c < 2; ++c)
                    {
                            double& x = x2[c];
                            const double y = q.b0 * x + band.z1[c];
                            band.z1[c] = q.b1 * x - q.a1 * y + band.z2[c];
                            band.z2[c] = q.b2 * x - q.a2 * y;
                            x = y;
                    }
                }
                for (int c = 0; c < 2; ++c)
                    io[c][j] = (float) eqkit::softBound (x2[c] * levelGain);
            }
            i += m;
        }
        for (auto& band : bands)
            for (int c = 0; c < 2; ++c)
            {
                if (std::abs (band.z1[c]) < 1.0e-30)
                    band.z1[c] = 0.0;
                if (std::abs (band.z2[c]) < 1.0e-30)
                    band.z2[c] = 0.0;
            }
    }

private:
    static constexpr int kChunk = 64; ///< samples between two filter designs while something moves

    struct Shape
    {
        double gain = 0.0, logHz = 6.9, logQ = 0.0;
    };
    struct Band
    {
        Shape now, target;
        eqkit::Bq coeffs, from;
        bool active = false, ramping = false;
        eqkit::FitMemory memory;
        double z1[2] = {}, z2[2] = {};
    };

    void design (Band& band) noexcept
    {
        if (band.now.gain == 0.0)
        {
            band.coeffs = {};
            return;
        }
        band.coeffs = eqkit::design ({ eqkit::Kind::Bell, std::exp (band.now.logHz), band.now.gain, std::exp (band.now.logQ) },
                                     fs, &band.memory);
    }

    void glide() noexcept
    {
        for (auto& band : bands)
        {
            auto& now = band.now;
            const auto& to = band.target;
            band.ramping = false;
            if (now.gain == to.gain && now.logHz == to.logHz && now.logQ == to.logQ)
            {
                if (now.gain == 0.0 && band.active) // the ramp down to nothing has been heard
                {
                    band.active = false;
                    band.z1[0] = band.z1[1] = band.z2[0] = band.z2[1] = 0.0;
                }
                continue;
            }
            const auto step = [this] (double& v, double t, double near) { v = std::abs (t - v) < near ? t : v + follow * (t - v); };
            const bool silent = now.gain == 0.0 && to.gain == 0.0;
            step (now.gain, to.gain, 0.01);
            step (now.logHz, to.logHz, 0.001);
            step (now.logQ, to.logQ, 0.001);
            if (! silent)
            {
                band.from = band.coeffs;
                design (band);
                band.active = band.ramping = true;
            }
        }
    }

    const bool bass;
    double fs = 44100.0, follow = 0.1, lastLevel = 0.0, levelGain = 1.0;
    int counter = 0;
    bool first = true;
    Band bands[eq::kBands];
    Knob level;
};
} // namespace ofx::rigchain
