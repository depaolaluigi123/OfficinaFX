// Officina VCA Compressor - DSP engine (no JUCE types, double precision state).
#pragma once

#include <ofx/dsp/DynKit.h>
#include "VCACompressorIds.h"

namespace ofx::vcacompressor
{
struct BlockMeters
{
    double inPeak[2] {}, outPeak[2] {};
    double gr[3] {}; ///< [0] = largest gain reduction (dB) in the block
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    int getLatency() const noexcept { return 0; }

    /** v = parameter values (indexed by P, real units), processes in place. */
    void process (const float* v, float* l, float* r, int n, double bpm, BlockMeters& m);

    /** Ratio / attack / release as the model really uses them (snapped for the Bus model). */
    static double effectiveRatio (int model, double ratio);
    static double effectiveAttack (int model, double ms);
    static double effectiveRelease (int model, double ms);

private:
    struct Channel
    {
        dsp::Biquad hp, tiltLow, tiltHigh;
        kit::PeakEnv peak;
        kit::RmsEnv rms;
        kit::ProgramMemory memory;
        kit::Analog analog;
        double gr = 0.0, lastWet = 0.0;
    };

    void updateFilters (int hpfIndex, bool scTilt);

    double fs = 44100.0;
    Channel ch[2];
    kit::Smooth smThreshold, smRatio, smMakeup, smMix, smOut;
    int lastHpf = -1;
    bool lastScTilt = false;
};
} // namespace ofx::vcacompressor
