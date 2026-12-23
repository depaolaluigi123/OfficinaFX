// Officina Diode Compressor - DSP engine: compressor with sibilance sidechain emphasis, diode-style colour, peak limiter.
#pragma once

#include <ofx/dsp/DynKit.h>
#include "DiodeCompressorIds.h"

namespace ofx::diodecompressor
{
struct BlockMeters
{
    double inPeak[2] {}, outPeak[2] {};
    double gr[3] {}; ///< [0] = compressor reduction, [1] = limiter reduction (dB), largest in the block
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;
    int getLatency() const noexcept { return 0; }
    void process (const float* v, float* l, float* r, int n, double bpm, BlockMeters& m);

    static double thresholdDb (double compress) noexcept { return -0.4 * compress; }

private:
    struct Channel
    {
        dsp::Biquad emphasis;
        kit::Analog analog;
    };

    double fs = 44100.0;
    Channel ch[2];
    kit::PeakEnv env;
    kit::PeakLimiter limiter;
    kit::Smooth smIn, smOut, smMix, smThr, smAnalog;
    double gr = 0.0;
    int lastDeEss = -1;
};
} // namespace ofx::diodecompressor
