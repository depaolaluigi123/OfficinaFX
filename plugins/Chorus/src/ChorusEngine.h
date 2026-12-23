// Officina Chorus - DSP engine (no JUCE types: usable from tests and from the editor).
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/SmoothedParam.h>

#include <algorithm>
#include <cmath>

namespace ofx::chorus
{
inline constexpr int kMaxVoices = 4;
inline constexpr int kEnsembleTaps = 3;
inline constexpr double kEnsembleFastWeight = 0.12;
inline constexpr double kEnsembleFastRatio = 8.7;
inline constexpr double kEnsembleFastMaxHz = 7.0;
inline constexpr double kRightPhaseOffset = 0.25; ///< cycles at width 100 %, chorus mode
inline constexpr double kEnsembleRotation = 1.0 / 6.0;

/** Modulation amplitude in ms: depth (0..1) of min (5, 0.9 (delay - 0.5)), divided by max (1, rate) so that fast
    rates do not go out of tune. */
inline double modulationMs (double depth, double delayMs, double rateHz) noexcept
{
    return depth * std::min (5.0, 0.9 * (delayMs - 0.5)) / std::max (1.0, rateHz);
}

/** Peak pitch deviation (fraction of the frequency, 0.03 = 3 %) of one sine-modulated tap. */
inline double peakPitchDeviation (double rateHz, double amplitudeMs) noexcept
{
    return dsp::kTwoPi * rateHz * amplitudeMs * 0.001;
}

/** Balance law with unity gain at the centre (pan -1 .. +1). The right gain is the left gain of the mirrored pan,
    so that pan 0 gives bit-identical gains. */
inline double panGainLeft (double pan) noexcept
{
    return 1.4142135623730951 * std::cos ((std::clamp (pan, -1.0, 1.0) + 1.0) * dsp::kPi * 0.25);
}

struct Params
{
    int mode = 0;       ///< 0 chorus, 1 ensemble
    int voices = 2;     ///< 1..4 (ignored by the ensemble)
    double rate = 0.6;  ///< Hz
    double depth = 0.4; ///< 0..1
    double delayMs = 10.0;
    double width = 1.0; ///< 0..1
    double lowCutHz = 100.0;
    double toneHz = 12000.0;
    double mix = 0.5;   ///< 0..1
    double outGain = 1.0;
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
    double phase = 0.0; ///< slow LFO phase (cycles, 0..1) at the end of the block
};

class Engine
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    /** Clears delay lines and filter states only (LFO phases and smoothers stay). */
    void clearHistory() noexcept;

    /** In place; left and right may be the same pointer only when mono is on (not used by the plugin). */
    void process (const Params& p, float* left, float* right, int n, BlockMeters& meters) noexcept;

private:
    static constexpr int kTick = 16; ///< filter coefficients are refreshed every kTick samples

    struct Chan
    {
        dsp::FractionalDelay line;
        dsp::Biquad hp;
        double lp = 0.0;
    };

    void snapTo (const Params& p) noexcept;
    void applyModeTargets (const Params& p, bool snap) noexcept;
    void updateFilters (bool force) noexcept;

    double fs = 44100.0;
    Chan chan[2];

    dsp::SmoothedParam sDelay, sDepth, sRate, sWidth, sLowCut, sTone, sMix, sGain;
    dsp::SmoothedParam sVoiceGain[kMaxVoices], sVoiceOffset[kMaxVoices];

    double phase = 0.0, fastPhase = 0.0;
    int modeCur = 0;
    double wetFade = 1.0, fadeStep = 0.01;
    bool first = true, wasMono = false;
    int tick = 0;
    double usedLowCut = -1.0, usedTone = -1.0, lpCoef = 1.0;
};
} // namespace ofx::chorus
