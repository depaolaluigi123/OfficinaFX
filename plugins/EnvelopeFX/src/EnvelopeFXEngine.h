// Officina EnvelopeFX - transient detector, envelope generator and the swept targets. GPLv3.
#pragma once

#include "EnvelopeFXCommon.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>

#include <algorithm>
#include <atomic>

namespace ofx::envelopefx
{
struct Params
{
    double envLengthMs = 300.0;
    int sync = 0;
    double sensitivity = 0.5;
    double volume = -0.5; // -1 .. 1
    double lowCut = 0.0, lowCutRes = 0.2, highCut = 0.0, highCutRes = 0.2; // 0 .. 1
    double glitch = 0.0;
    double delayAmount = 0.0, delayFactor = 0.25, delayFeedback = 0.4;
    double delayLowCut = 100.0, delayLowRes = 0.0, delayHighCut = 8000.0, delayHighRes = 0.0;
    double mix = 1.0;
    bool mono = false;
};

struct BlockMeters
{
    double outPeak[2] = { 0.0, 0.0 };
};

class Engine
{
public:
    static constexpr double kMaxDelaySeconds = 4.0;
    static constexpr double kMaxGlitchSliceSeconds = 0.12;

    void prepare (double sampleRate);
    void process (const Params& p, const dsp::HostTempo& tempo, float* l, float* r, int n, BlockMeters& m);

    /** Length of the glitch slice for an envelope of `lengthMs` (envelope / 8, limited to 5 .. 120 ms). */
    static double glitchSliceSeconds (double lengthMs) noexcept
    {
        return std::clamp (lengthMs * 0.001 / 8.0, 0.005, kMaxGlitchSliceSeconds);
    }

    // Published for the editor and the tests.
    std::atomic<float> envValue { 0.0f };    ///< current envelope level 0 .. 1
    std::atomic<float> envProgress { -1.0f }; ///< 0 .. 1 while an envelope runs, -1 when idle
    std::atomic<int> triggerCount { 0 };

    /** Clears detector, envelope, glitch slice, filters and delay (no allocation). */
    void reset() noexcept;

private:
    static double qFromRes (double res) noexcept { return 0.70710678 * std::pow (5.656854, std::clamp (res, 0.0, 1.0)); }

    double fs = 44100.0;
    // detector
    double fast = 0.0, slowSq = 0.0, fastRel = 0.0, slowRel = 0.0;
    bool armed = true;
    int holdoff = 0;
    // envelope
    bool running = false;
    double runPos = 0.0, lenSamples = 1.0, es = 0.0, esCoef = 0.0;
    // glitch
    std::vector<float> slice[2];
    bool glitchActive = false;
    int glitchPos = 0, sliceLen = 1, fadeLen = 1;
    double gMix = 0.0, gCoef = 0.0;
    std::uint32_t rng = 12345u;
    // filters
    dsp::SvfFilter hp[2], lp[2];
    bool hpActive = false, lpActive = false;
    // delay
    dsp::FractionalDelay delay[2];
    dsp::SvfFilter dHp[2], dLp[2];
    util::DcBlocker dc[2];
    double delayCur = 100.0, delayCoef = 0.0;
    bool delayInit = false;
};
} // namespace ofx::envelopefx
