// Officina Transient Shaper - DSP engine (no JUCE dependency).
#pragma once

#include "TransientShaperIds.h"

#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/SmoothedParam.h>

#include <array>

namespace ofx::transientshaper
{
/** Snapshot of all parameters in real units. Amounts are in percent (-100 .. +100). */
struct Params
{
    int mode = kWide;
    float attack = 0.0f, attackSens = 70.0f, attackDuration = 10.0f;
    int attackShape = kMedium;
    float sustain = 0.0f, sustainSens = 70.0f, sustainDuration = 300.0f;
    int sustainShape = kMedium;
    float xover[3] { 150.0f, 1200.0f, 6000.0f };
    bool bandOn[4] { true, true, true, true };
    float bandAttack[4] { 0.0f, 0.0f, 0.0f, 0.0f };
    float bandSustain[4] { 0.0f, 0.0f, 0.0f, 0.0f };
    int guard = kGuardOff;
    float mix = 100.0f; // percent
    float outGain = 0.0f;
    int listen = kListenOff;
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] { 0.0, 0.0 };
    double outPeak[2] { 0.0, 0.0 };
    double attackGainDb = 0.0; // largest absolute value
    double sustainGainDb = 0.0;
};

/** Level-independent envelope analysis of one (stereo-linked) signal. Every quantity is a dB
    *difference between envelopes, so the result does not depend on the absolute level.
      P  : held peak (instant attack, hold, exponential release)
      F  : fast envelope (follows P up in ~0.2 ms, down with P)
      S  : slow envelope (follows P up in `attackDuration`, down with P)
      S2 : very slow envelope (instant attack, release = `sustainDuration`)
    gapA = dB(F) - dB(S) > 0 only while a transient is rising;
    gapS = dB(S2) - dB(F) > 0 only while the signal decays faster than `sustainDuration`. */
class Analyzer
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setHoldMs (double ms) noexcept;
    void setDurations (double attackDurationMs, double sustainDurationMs) noexcept;

    struct Result
    {
        double gapA = 0.0, gapS = 0.0, weight = 0.0;
    };

    Result process (double peakIn) noexcept;

private:
    double fs = 44100.0;
    double releaseCoeff = 0.0, fastCoeff = 0.0, slowCoeff = 0.0, s2Coeff = 0.0;
    int holdSamples = 441, holdLeft = 0;
    double p = 0.0, f = 0.0, s = 0.0, s2 = 0.0;
};

class Engine
{
public:
    static constexpr double kOutputLimit = 63.0;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** In place. Returns false when a non-finite value was found (state reset, block silenced). */
    bool process (const Params& params, float* left, float* right, int n, BlockMeters& meters) noexcept;

private:
    static constexpr int kBands = 4;

    struct BandState
    {
        Analyzer analyzer;
        double gainA = 0.0, gainS = 0.0; // smoothed dB
    };

    void applyParams (const Params& p) noexcept;
    void gains (BandState& b, double peak, double attackAmount, double sustainAmount, double& linA, double& linS) noexcept;
    static double shapeCurve (int shape, double x) noexcept;

    double fs = 44100.0;
    bool initialised = false;
    Params cur;
    int lastBands = 0;

    std::array<BandState, kBands> bands;
    std::array<ofx::dsp::Crossover, 2> crossover;
    std::array<ofx::dsp::SmoothedParam, kBands> attackAmt, sustainAmt; // -1 .. +1
    ofx::dsp::SmoothedParam mixSm, outSm;
    double attackSmooth = 0.0, sustainSmooth = 0.0; // coefficients of the gain smoothing
    double attackDz = 0.0, sustainDz = 0.0;         // dead zones in dB
    double limiterGain = 1.0, limiterRelease = 0.0;
    std::array<double, 3> xoverApplied { 0.0, 0.0, 0.0 };
};
} // namespace ofx::transientshaper
