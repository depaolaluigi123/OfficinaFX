// Pure DSP helpers of Officina Inductor EQ: step lists and band specs of the four voicings. GPLv3.
#pragma once

#include <ofx/dsp/EqKit.h>
#include "InductorEQIds.h"

#include <vector>

namespace ofx::inductoreq
{
inline constexpr int kStages = 8;

inline const std::vector<float>& hpfSteps() { static const std::vector<float> v { 0, 50, 80, 160, 300 }; return v; }
inline const std::vector<float>& lpfSteps() { static const std::vector<float> v { 0, 6000, 8000, 10000, 14000 }; return v; }
inline const std::vector<float>& lf3Steps() { static const std::vector<float> v { 35, 60, 110, 220 }; return v; }
inline const std::vector<float>& mf3Steps() { static const std::vector<float> v { 360, 700, 1600, 3200, 4800, 7200 }; return v; }
inline const std::vector<float>& lmf4Steps() { static const std::vector<float> v { 200, 300, 450, 600, 800, 1000, 1200 }; return v; }
inline const std::vector<float>& hmf4Steps() { static const std::vector<float> v { 1500, 2500, 3500, 5000, 7000, 9000, 12000, 15000 }; return v; }
inline const std::vector<float>& massBassSteps() { static const std::vector<float> v { 30, 50, 80, 120, 200, 300 }; return v; }
inline const std::vector<float>& massTrebleSteps() { static const std::vector<float> v { 1500, 2500, 4000, 6000, 8000, 10000 }; return v; }
inline const std::vector<float>& massTopSteps() { static const std::vector<float> v { 5000, 8000, 10000, 12000, 16000, 20000 }; return v; }
inline const std::vector<float>& tubeLowSteps() { static const std::vector<float> v { 30, 50, 80, 120, 200, 300 }; return v; }
inline const std::vector<float>& tubeMidSteps() { static const std::vector<float> v { 500, 800, 1200, 2000, 3000, 4500, 6000 }; return v; }
inline const std::vector<float>& tubeHighSteps() { static const std::vector<float> v { 3000, 5000, 8000, 10000, 16000 }; return v; }

struct Settings
{
    int model = kThreeBand, stereoMode = kLinked;
    // Three-band / four-band (the shared members are reused by both)
    float hpf = 0, lpf = 0, lfFreq = 1, lfGain = 0, mfFreq = 3, mfGain = 0, hfGain = 0;
    float lmfFreq = 3, lmfGain = 0, hmfFreq = 3, hmfGain = 0;
    bool lmfHiQ = false, hmfHiQ = false;
    // Mastering: index 0 bass, 1 treble, 2 top
    float mFreq[3] = {}, mGain[3] = {}, mGainB[3] = {};
    int mWidth[3] = { kMedium, kMedium, kMedium };
    bool mBell[3] = {};
    // Tube shelf
    float tlFreq = 2, tlBoost = 0, tlCut = 0, tmFreq = 3, tmGain = 0, thFreq = 2, thGain = 0;
};

inline double shelfQForWidth (int w) noexcept { return w == kNarrow ? 0.9 : w == kMedium ? 0.6 : 0.42; }
inline double bellQForWidth (int w) noexcept { return w == kNarrow ? 2.4 : w == kMedium ? 1.1 : 0.55; }

/** Stage specs for one channel: `channel` selects gain A (0) or gain B (1) of the mastering voicing when the
    stereo mode is not linked. */
inline void makeSpecs (const Settings& s, int channel, eqkit::Spec* out) noexcept
{
    using eqkit::Kind;
    using eqkit::Spec;
    for (int i = 0; i < kStages; ++i)
        out[i] = {};
    auto stepHz = [] (const std::vector<float>& l, float idx) { return (double) eqkit::stepValue (l, idx); };
    const double butter = 0.70710678118654752;
    switch (s.model)
    {
        case kThreeBand:
        {
            const double h = stepHz (hpfSteps(), s.hpf);
            if (h > 0.0)
                out[0] = { Kind::HighPass2, h, 0.0, butter };
            out[1] = { Kind::LowShelf, stepHz (lf3Steps(), s.lfFreq), s.lfGain, 0.6 };
            out[2] = { Kind::Bell, stepHz (mf3Steps(), s.mfFreq), s.mfGain, 1.4 };
            out[3] = { Kind::HighShelf, 12000.0, s.hfGain, 0.6 };
            break;
        }
        case kFourBand:
        {
            const double h = stepHz (hpfSteps(), s.hpf), l = stepHz (lpfSteps(), s.lpf);
            if (h > 0.0)
                out[0] = { Kind::HighPass2, h, 0.0, butter };
            out[1] = { Kind::LowShelf, stepHz (lf3Steps(), s.lfFreq), s.lfGain, 0.6 };
            out[2] = { Kind::Bell, stepHz (lmf4Steps(), s.lmfFreq), s.lmfGain, s.lmfHiQ ? 2.5 : 0.8 };
            out[3] = { Kind::Bell, stepHz (hmf4Steps(), s.hmfFreq), s.hmfGain, s.hmfHiQ ? 2.5 : 0.8 };
            out[4] = { Kind::HighShelf, 12000.0, s.hfGain, 0.6 };
            if (l > 0.0)
                out[5] = { Kind::LowPass2, l, 0.0, butter };
            break;
        }
        case kMastering:
        {
            const std::vector<float>* lists[3] = { &massBassSteps(), &massTrebleSteps(), &massTopSteps() };
            for (int b = 0; b < 3; ++b)
            {
                const double g = (s.stereoMode == kLinked || channel == 0) ? s.mGain[b] : s.mGainB[b];
                const double f = stepHz (*lists[b], s.mFreq[b]);
                if (s.mBell[b])
                    out[b] = { Kind::Bell, f, g, bellQForWidth (s.mWidth[b]) };
                else
                    out[b] = { b == 0 ? Kind::LowShelf : Kind::HighShelf, f, g, shelfQForWidth (s.mWidth[b]) };
            }
            break;
        }
        default:
        {
            const double f = stepHz (tubeLowSteps(), s.tlFreq);
            out[0] = { Kind::LowShelf1, f, s.tlBoost, 1.0 };
            out[1] = { Kind::LowShelf1, f * 2.5, -s.tlCut, 1.0 };
            out[2] = { Kind::Bell, stepHz (tubeMidSteps(), s.tmFreq), s.tmGain, 0.9 };
            out[3] = { Kind::HighShelf, stepHz (tubeHighSteps(), s.thFreq), s.thGain, 0.6 };
            break;
        }
    }
}

/** Combined response in dB of channel `channel` (display and tests). */
inline double totalResponseDb (const Settings& s, int channel, double fs, double hz) noexcept
{
    eqkit::Spec sp[kStages];
    makeSpecs (s, channel, sp);
    double db = 0.0;
    for (const auto& x : sp)
        db += eqkit::responseDb (x, fs, hz);
    return db;
}
} // namespace ofx::inductoreq
