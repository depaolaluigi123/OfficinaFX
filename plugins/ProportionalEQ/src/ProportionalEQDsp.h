// Pure DSP helpers of Officina Proportional EQ: step lists, proportional Q, band specs. GPLv3.
#pragma once

#include <ofx/dsp/EqKit.h>
#include "ProportionalEQIds.h"

#include <vector>

namespace ofx::proportionaleq
{
inline constexpr int kStages = 12;
inline constexpr double kGraphicHz[10] = { 31.0, 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };

/** Frequency step lists, indexed by layout then band (low to high). */
inline const std::vector<float>& stepList (int layout, int band)
{
    static const std::vector<float> three[3] = { { 50, 100, 200, 300, 400 },
                                                 { 400, 800, 1500, 3000, 5000, 8000, 12000 },
                                                 { 7000, 10000, 12500, 15000, 20000 } };
    static const std::vector<float> four[4] = { { 30, 40, 50, 100, 200, 300, 400 },
                                                { 75, 150, 180, 240, 500, 700, 1000 },
                                                { 800, 1500, 3000, 5000, 8000, 10000, 12500 },
                                                { 5000, 7000, 10000, 12500, 15000, 20000 } };
    return layout == 0 ? three[std::clamp (band, 0, 2)] : four[std::clamp (band, 0, 3)];
}

struct Settings
{
    int layout = kThreeBand;
    bool stepped = true, bandLimit = false;
    float idx[4] = {};    ///< frequency step index per band (low to high)
    float gain[4] = {};   ///< dB per band (low to high)
    bool peak[4] = {};    ///< shelf (false) or peak (true), used by the lowest and highest band
    float graphic[10] = {};
};

/** Q that grows with the amount of boost or cut: 0.5 up to +-2 dB, 2.5 at +-12 dB. */
inline double proportionalQ (double gainDb) noexcept
{
    return 0.5 + 2.0 * std::clamp ((std::abs (gainDb) - 2.0) / 10.0, 0.0, 1.0);
}

inline double shelfQ (double gainDb) noexcept { return 0.5 + 0.25 * (proportionalQ (gainDb) - 0.5); }
inline double graphicQ (double gainDb) noexcept { return 0.9 + 0.8 * (proportionalQ (gainDb) - 0.5); }

inline double effectiveGain (double gainDb, bool stepped) noexcept
{
    return stepped ? 2.0 * std::round (gainDb / 2.0) : gainDb;
}

/** Stage specs for the current settings: bands first, then the band-limit high-pass / low-pass. */
inline void makeSpecs (const Settings& s, eqkit::Spec* out) noexcept
{
    using eqkit::Kind;
    using eqkit::Spec;
    for (int i = 0; i < kStages; ++i)
        out[i] = {};
    if (s.layout == kGraphic)
    {
        for (int i = 0; i < 10; ++i)
        {
            const double g = effectiveGain (s.graphic[i], s.stepped);
            out[i] = { Kind::Bell, kGraphicHz[i], g, graphicQ (g) };
        }
        return;
    }
    const int nb = s.layout == kThreeBand ? 3 : 4;
    for (int b = 0; b < nb; ++b)
    {
        const double g = effectiveGain (s.gain[b], s.stepped);
        const double f = eqkit::stepValue (stepList (s.layout, b), s.idx[b]);
        const bool edge = b == 0 || b == nb - 1;
        if (edge && ! s.peak[b])
            out[b] = { b == 0 ? Kind::LowShelf : Kind::HighShelf, f, g, shelfQ (g) };
        else
            out[b] = { Kind::Bell, f, g, proportionalQ (g) };
    }
    if (s.bandLimit)
    {
        out[10] = { Kind::HighPass2, 50.0, 0.0, 0.70710678118654752 };
        out[11] = { Kind::LowPass2, 15000.0, 0.0, 0.70710678118654752 };
    }
}

/** Combined response in dB of the stages (display and tests). */
inline double totalResponseDb (const Settings& s, double fs, double hz) noexcept
{
    eqkit::Spec sp[kStages];
    makeSpecs (s, sp);
    double db = 0.0;
    for (const auto& x : sp)
        db += eqkit::responseDb (x, fs, hz);
    return db;
}
} // namespace ofx::proportionaleq
