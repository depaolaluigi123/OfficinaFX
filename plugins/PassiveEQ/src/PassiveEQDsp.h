// Pure DSP helpers of Officina Passive EQ: step lists, dial-to-dB laws and band specs. GPLv3.
#pragma once

#include <ofx/dsp/EqKit.h>
#include "PassiveEQIds.h"

#include <vector>

namespace ofx::passiveeq
{
inline constexpr int kStages = 7;

inline const std::vector<float>& lowSteps() { static const std::vector<float> v { 20, 30, 60, 100 }; return v; }
inline const std::vector<float>& highSteps() { static const std::vector<float> v { 3000, 4000, 5000, 8000, 10000, 12000, 16000 }; return v; }
inline const std::vector<float>& highAttenSteps() { static const std::vector<float> v { 5000, 10000, 20000 }; return v; }
inline const std::vector<float>& lmSteps() { static const std::vector<float> v { 200, 300, 500, 700, 1000 }; return v; }
inline const std::vector<float>& midSteps() { static const std::vector<float> v { 200, 300, 500, 700, 1000, 1500, 2000, 3000, 4000, 5000, 7000 }; return v; }
inline const std::vector<float>& hmSteps() { static const std::vector<float> v { 1500, 2000, 3000, 4000, 5000 }; return v; }

struct Settings
{
    int section = kBoth;
    float lowFreq = 2, lowBoost = 0, lowAtten = 0, highFreq = 4, highBoost = 0, bandwidth = 5, highAttenFreq = 1, highAtten = 0;
    float lmFreq = 2, lmPeak = 0, midFreq = 5, midDip = 0, hmFreq = 2, hmPeak = 0;
};

// Dial (0..10) to dB laws. The low boost is stronger than the low cut and the cut corner sits higher, so using
// both at the same setting leaves a lift at the bottom with a dip above it.
inline double lowBoostDb (double dial) noexcept { return 1.8 * dial; }
inline double lowAttenDb (double dial) noexcept { return -1.2 * dial; }
inline double highBoostDb (double dial) noexcept { return 1.6 * dial; }
inline double highAttenDb (double dial) noexcept { return -1.2 * dial; }
inline double peakDb (double dial) noexcept { return 1.2 * dial; }
inline double dipDb (double dial) noexcept { return -1.2 * dial; }
/** Bandwidth dial: 0 = sharp (Q 3), 10 = broad (Q 0.5). */
inline double bandwidthQ (double dial) noexcept { return 3.0 * std::pow (0.5 / 3.0, std::clamp (dial, 0.0, 10.0) / 10.0); }
inline constexpr double kLowCutCornerRatio = 2.5;

inline void makeSpecs (const Settings& s, eqkit::Spec* out) noexcept
{
    using eqkit::Kind;
    using eqkit::Spec;
    for (int i = 0; i < kStages; ++i)
        out[i] = {};
    auto hz = [] (const std::vector<float>& l, float idx) { return (double) eqkit::stepValue (l, idx); };
    // a section that is switched off keeps its stages with zero gain, so the change glides instead of clicking
    const double prog = s.section != kMid ? 1.0 : 0.0, mid = s.section != kProgram ? 1.0 : 0.0;
    const double lf = hz (lowSteps(), s.lowFreq);
    out[0] = { Kind::LowShelf1, lf, prog * lowBoostDb (s.lowBoost), 1.0 };
    out[1] = { Kind::LowShelf1, lf * kLowCutCornerRatio, prog * lowAttenDb (s.lowAtten), 1.0 };
    out[2] = { Kind::Bell, hz (highSteps(), s.highFreq), prog * highBoostDb (s.highBoost), bandwidthQ (s.bandwidth) };
    out[3] = { Kind::HighShelf1, hz (highAttenSteps(), s.highAttenFreq), prog * highAttenDb (s.highAtten), 1.0 };
    out[4] = { Kind::Bell, hz (lmSteps(), s.lmFreq), mid * peakDb (s.lmPeak), 0.9 };
    out[5] = { Kind::Bell, hz (midSteps(), s.midFreq), mid * dipDb (s.midDip), 1.1 };
    out[6] = { Kind::Bell, hz (hmSteps(), s.hmFreq), mid * peakDb (s.hmPeak), 1.1 };
}

inline double totalResponseDb (const Settings& s, double fs, double hz) noexcept
{
    eqkit::Spec sp[kStages];
    makeSpecs (s, sp);
    double db = 0.0;
    for (const auto& x : sp)
        db += eqkit::responseDb (x, fs, hz);
    return db;
}
} // namespace ofx::passiveeq
