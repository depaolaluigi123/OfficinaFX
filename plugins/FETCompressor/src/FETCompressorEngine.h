// Officina FET Compressor - DSP engine: fast peak compressor, saturation stage oversampled 2x (juce-free except the oversampler).
#pragma once

#include <ofx/dsp/DynKit.h>
#include "FETCompressorIds.h"

#include <ofx/dsp/DelayLine.h>
#include <ofx/dsp/Oversampler.h>

#include <vector>

namespace ofx::fetcompressor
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
    int getLatency() const noexcept { return latency; }
    void process (const float* v, float* l, float* r, int n, double bpm, BlockMeters& m);

    /** Attack time in microseconds / release in ms for the 1..7 front-panel scales. */
    static double attackMicros (double scale) noexcept;
    static double releaseMillis (double scale) noexcept;

private:
    void processChunk (const float* v, float* l, float* r, int n, BlockMeters& m);

    double fs = 44100.0;
    int maxBlock = 0, latency = 0;
    dsp::Oversampler os;
    dsp::DelayLine dryDelay[2];
    std::vector<float> dryBuf[2];
    kit::PeakEnv env;
    kit::ProgramMemory memory;
    kit::DcBlock dc[2];
    kit::Analog analog[2];
    kit::Smooth smIn, smOut, smMix;
    double gr = 0.0;
};
} // namespace ofx::fetcompressor
