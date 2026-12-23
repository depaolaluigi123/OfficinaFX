// Pure DSP helpers of Officina Console EQ: band specs for the two flavours. GPLv3.
#pragma once

#include "ConsoleEQIds.h"
#include <ofx/dsp/EqKit.h>

namespace ofx::consoleeq
{
inline constexpr int kStages = 7;       // 0..2 filters (high-pass 1st + 2nd order, low-pass), 3..6 bands
inline constexpr int kFilterStages = 3;

struct Settings
{
    int flavour = kGainDependentQ;
    float hpf = kHpfMin, lpf = kLpfMax;
    float lfGain = 0, lfFreq = 100, lmfGain = 0, lmfFreq = 800, lmfQ = 1, hmfGain = 0, hmfFreq = 3000, hmfQ = 1,
          hfGain = 0, hfFreq = 8000;
    bool lfBell = false, lmfDiv3 = false, hmfMul3 = false, hfBell = false;
};

inline bool hpfIsOff (float v) noexcept { return v < 15.7f; }
inline bool lpfIsOff (float v) noexcept { return v >= 23000.0f; }

/** Q of the shelves: Classic overshoots slightly (about 0.8 dB at 12 dB), Modern does not. */
inline double shelfQ (int flavour) noexcept { return flavour == kGainDependentQ ? 1.0 : 0.6; }

/** Bell Q of the low and high bands in bell mode: Classic follows the gain, Modern is constant. */
inline double fixedBellQ (int flavour, double gainDb) noexcept
{
    return flavour == kGainDependentQ ? 0.55 + 0.045 * std::abs (gainDb) : 1.0;
}

/** Q of the two mid bands: Classic narrows as the gain grows, Modern is the knob value. */
inline double midQ (int flavour, double q, double gainDb) noexcept
{
    return flavour == kGainDependentQ ? q * (0.6 + 0.4 * std::min (1.0, std::abs (gainDb) / 12.0)) : q;
}

inline void makeSpecs (const Settings& s, eqkit::Spec* out) noexcept
{
    using eqkit::Kind;
    using eqkit::Spec;
    for (int i = 0; i < kStages; ++i)
        out[i] = {};
    if (! hpfIsOff (s.hpf))
    {
        out[0] = { Kind::HighPass1, s.hpf, 0.0, 1.0 };
        out[1] = { Kind::HighPass2, s.hpf, 0.0, 1.0 }; // 3rd-order Butterworth: 1st order + Q = 1
    }
    if (! lpfIsOff (s.lpf))
        out[2] = { Kind::LowPass2, s.lpf, 0.0, 0.70710678118654752 };
    out[3] = s.lfBell ? Spec { Kind::Bell, s.lfFreq, s.lfGain, fixedBellQ (s.flavour, s.lfGain) }
                      : Spec { Kind::LowShelf, s.lfFreq, s.lfGain, shelfQ (s.flavour) };
    out[4] = { Kind::Bell, s.lmfDiv3 ? s.lmfFreq / 3.0 : s.lmfFreq, s.lmfGain, midQ (s.flavour, s.lmfQ, s.lmfGain) };
    out[5] = { Kind::Bell, s.hmfMul3 ? s.hmfFreq * 3.0 : s.hmfFreq, s.hmfGain, midQ (s.flavour, s.hmfQ, s.hmfGain) };
    out[6] = s.hfBell ? Spec { Kind::Bell, s.hfFreq, s.hfGain, fixedBellQ (s.flavour, s.hfGain) }
                      : Spec { Kind::HighShelf, s.hfFreq, s.hfGain, shelfQ (s.flavour) };
}

inline double totalResponseDb (const Settings& s, double fs, double hz, bool withFilters = true) noexcept
{
    eqkit::Spec sp[kStages];
    makeSpecs (s, sp);
    double db = 0.0;
    for (int i = withFilters ? 0 : kFilterStages; i < kStages; ++i)
        db += eqkit::responseDb (sp[i], fs, hz);
    return db;
}
} // namespace ofx::consoleeq
