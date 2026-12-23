// Officina Tube Comp - DSP engine: tube style gain computer, multi-stage release, M/S option.
#pragma once

#include <ofx/dsp/DynKit.h>
#include "TubeCompIds.h"

namespace ofx::tubecomp
{
struct BlockMeters
{
    double inPeak[2] {}, outPeak[2] {};
    double gr[3] {}; ///< [0] = channel 1 (left / mid), [1] = channel 2 (right / side), largest in the block
};

/** One of the six time-constant presets: attack and up to three release stages (share of the reduction, ms). */
struct TimeConstant
{
    double attackMs;
    int stages;
    double share[3];
    double releaseMs[3];
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    int getLatency() const noexcept { return 0; }
    void process (const float* v, float* l, float* r, int n, double bpm, BlockMeters& m);

    static const TimeConstant& timeConstant (int index) noexcept; // 1..6
    /** Gain reduction (dB, >= 0) for `overDb` dB above the threshold; kneeDb is the soft-knee width. */
    static double gainReduction (double overDb, double kneeDb) noexcept;
    static double thresholdDb (double knob) noexcept { return -3.0 * knob; }

private:
    struct Channel
    {
        kit::PeakEnv peak;
        kit::Analog analog;
        double g[3] {};
    };

    double fs = 44100.0;
    Channel ch[2];
    kit::Smooth smIn[2], smOut[2], smMix, smDrive;
};
} // namespace ofx::tubecomp
