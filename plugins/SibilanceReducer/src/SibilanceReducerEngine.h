// Officina Sibilance Reducer - DSP engine (no JUCE dependency).
#pragma once

#include "SibilanceReducerIds.h"

#include <ofx/dsp/DelayLine.h>
#include <ofx/dsp/LevelDetector.h>
#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>

#include <array>

namespace ofx::sibilancereducer
{
struct Params
{
    float detLow = 4000.0f, detHigh = 10000.0f, suppLow = 4000.0f, suppHigh = 10000.0f;
    bool linkBands = true;
    int mode = kSplit, filterShape = kBand;
    float threshold = -30.0f;
    bool autoThreshold = false;
    float ratio = 4.0f, range = -12.0f, attack = 1.0f, release = 80.0f, lookahead = 1.0f;
    int listen = kListenOff;
    float mix = 100.0f, outGain = 0.0f;
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] { 0.0, 0.0 };
    double outPeak[2] { 0.0, 0.0 };
    double reductionDb = 0.0;
    double detectorDb = -200.0;
};

class Engine
{
public:
    static constexpr double kMaxLookaheadMs = 5.0;
    static constexpr double kOutputLimit = 63.0;

    static int lookaheadSamples (float lookaheadMs, double sampleRate) noexcept;

    void prepare (double sampleRate);
    void reset() noexcept;
    bool process (const Params& params, float* left, float* right, int n, BlockMeters& meters) noexcept;

private:
    void applyParams (const Params& p) noexcept;

    double fs = 44100.0;
    bool initialised = false;
    Params cur;

    // detection chain (per channel)
    std::array<ofx::dsp::SvfFilter, 2> detHp, detLp;
    std::array<ofx::dsp::LevelDetector, 2> bandDetector, wideDetector;
    // audio path (per channel)
    std::array<ofx::dsp::DelayLine, 2> delay;
    std::array<ofx::dsp::SvfFilter, 2> suppFilter;

    ofx::dsp::SmoothedParam mixSm, outSm;
    double gainDb = 0.0; // smoothed reduction (<= 0)
    double attackCoeff = 0.0, releaseCoeff = 0.0;
    double detLowApplied = 0.0, detHighApplied = 0.0, suppFcApplied = 0.0, suppQApplied = 0.0;
    int shapeApplied = -1;
};
} // namespace ofx::sibilancereducer
