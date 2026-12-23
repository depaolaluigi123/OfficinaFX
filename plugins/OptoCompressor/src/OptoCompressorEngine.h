// Officina Opto Compressor - DSP engine: RMS-ish detector driving an "optical cell" gain-reduction model.
#pragma once

#include <ofx/dsp/DynKit.h>
#include "OptoCompressorIds.h"

namespace ofx::optocompressor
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
    void process (const float* v, float* l, float* r, int n, double bpm, BlockMeters& m);

private:
    struct Channel
    {
        dsp::Biquad hfShelf, lowShelf;
        kit::RmsEnv rms;
        kit::Analog analog;
    };

    double fs = 44100.0;
    Channel ch[2];
    // optical cell state (stereo-linked)
    double fast = 0.0, slow = 0.0, memory = 0.0, gr = 0.0;
    double memC = 0.0, chargeC = 0.0, fastRelC = 0.0;
    kit::Smooth smGain, smMix, smOut, smHf;
    double lastHf = -1.0;
};
} // namespace ofx::optocompressor
