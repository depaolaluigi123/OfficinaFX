// Officina Smooth Compressor - DSP engine: clean stereo-linked compressor with punch, tempo-synced release and colour.
#pragma once

#include <ofx/dsp/DynKit.h>
#include "SmoothCompressorIds.h"

namespace ofx::smoothcompressor
{
struct BlockMeters
{
    double inPeak[2] {}, outPeak[2] {};
    double gr[3] {}; ///< [0] = compressor reduction, [1] = safety limiter reduction (dB)
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    int getLatency() const noexcept { return 0; }
    void process (const float* v, float* l, float* r, int n, double bpm, BlockMeters& m);

    /** Knee width in dB for the character (Electro: tight; Opto: grows with the ratio). */
    static double kneeDb (int character, double ratio) noexcept;
    /** Length in quarter-note beats of the release-sync item (1 = Off is index 0, returns 0). */
    static double syncBeats (int index) noexcept;
    static double gainReduction (double levelDb, double thresholdDb, double ratio, double kneeDb) noexcept;

private:
    double fs = 44100.0;
    kit::PeakEnv env;
    kit::ProgramMemory memory;
    kit::Analog analog[2], warmStage[2];
    kit::PeakLimiter limiter;
    kit::Smooth smThr, smRatio, smMakeup, smMix, smOut, smAnalog;
    double gr = 0.0;
    int onsetTimer = 0;
    bool armed = true;
};
} // namespace ofx::smoothcompressor
