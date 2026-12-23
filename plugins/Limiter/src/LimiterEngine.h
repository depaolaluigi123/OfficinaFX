// Officina Limiter - DSP engine (no JUCE dependency).
#pragma once

#include "LimiterIds.h"
#include "LimiterLimiter.h"

#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/Dither.h>
#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/TruePeakDetector.h>

#include <array>

namespace ofx::limiter
{
struct Params
{
    int mode = kSingle;
    float threshold = 0.0f, ceiling = -0.3f;
    bool linkFaders = false;
    float release = 30.0f;
    int autoRelease = kAutoOff, character = kTransparent;
    bool truePeak = false;
    float softKnee = 0.0f, enhance = 0.0f;
    bool autoGain = false;
    int ditherBits = kDitherOff, ditherShape = kTpdfFlat;
    int bandsN = 4;
    float xover[4] { 120.0f, 800.0f, 4000.0f, 10000.0f };
    float bandGain[5] { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    float bandRelease[5] { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    float bandPriority[5] { 100.0f, 100.0f, 100.0f, 100.0f, 100.0f };
    bool bandSolo[5] { false, false, false, false, false };
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] { 0.0, 0.0 };
    double outPeak[2] { 0.0, 0.0 };
    double truePeak = 0.0;     ///< linear
    double reductionDb = 0.0;  ///< positive
    double bandReductionDb[5] { 0.0, 0.0, 0.0, 0.0, 0.0 };
};

class Engine
{
public:
    static constexpr double kOutputLimit = 63.0;
    static constexpr double kSingleLookaheadMs = 1.5;
    static constexpr double kPunchyExtraMs = 1.0;

    /** Delay of the whole plugin in samples for the given settings. */
    static int latencySamples (int mode, int character, bool truePeak, double sampleRate) noexcept;
    /** Input gain (dB) that the settings apply before the limiter. */
    static double inputGainDb (const Params& p) noexcept;

    void prepare (double sampleRate);
    void reset() noexcept;
    bool process (const Params& params, float* left, float* right, int n, BlockMeters& meters) noexcept;

private:
    static int limiterDelay (double fs, bool punchy, bool truePeak) noexcept;
    void applyParams (const Params& p) noexcept;

    double fs = 44100.0;
    bool initialised = false;
    Params cur;
    int modeApplied = -1, bandsApplied = 0;

    LookaheadLimiter mainLimiter;
    std::array<LookaheadLimiter, 5> bandLimiter;
    std::array<ofx::dsp::Crossover, 2> crossover;
    std::array<double, 4> xoverApplied { 0.0, 0.0, 0.0, 0.0 };

    ofx::dsp::SmoothedParam inSm, compSm;
    std::array<ofx::dsp::SmoothedParam, 5> bandGainSm;

    ofx::dsp::Dither dither;
    int bitsApplied = -1, shapeApplied = -1;
    std::array<ofx::dsp::TruePeakDetector, 2> outTruePeak;
};
} // namespace ofx::limiter
