// Officina Tremolo Vibrato Pan - DSP engine: tempo-syncable AM, FM (vibrato) and auto-pan from LFOs. GPLv3.
#pragma once

#include "TremoloVibratoPanCommon.h"
#include "TremoloVibratoPanIds.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/TempoSync.h>

#include <array>

namespace ofx::tremolovibratopan
{
struct Params
{
    double rate = 4.0; ///< Hz
    int sync = 0;
    int waveform = kSine;
    bool amOn = true;
    double amDepth = 0.5, amPhase = 0.0; ///< depth 0..1, phase in cycles
    bool fmOn = false;
    double fmCents = 20.0, fmPhase = 0.0;
    bool panOn = false;
    double panRange = 0.5, panCenter = 0.0; ///< -1..1
    double xFactor = 1.0;
    double mix = 1.0, gain = 1.0;
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
};

class Engine
{
public:
    /** Fixed delay (seconds) of the FM path; the processor reports it as latency while FM is on. */
    static constexpr double kFmCentreSeconds = 0.040;
    static constexpr double kMaxSeconds = 0.090;

    static int fmLatencySamples (double sampleRate) noexcept { return (int) std::lround (kFmCentreSeconds * sampleRate); }

    void prepare (double sampleRate);
    void reset();
    void process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                  BlockMeters& meters);

    /** Gain of the AM stage for an LFO value in -1..1. */
    static double amGain (double depth, double lfo) noexcept { return 1.0 - depth * (0.5 - 0.5 * lfo); }

private:
    double fs = 44100.0, smooth = 0.999;
    std::array<dsp::FractionalDelay, 2> line;
    dsp::Lfo lfoAm, lfoFm, lfoPan;
    double fmDelay = 0.0, mixSm = 1.0, gainSm = 1.0;
    bool firstBlock = true;
    bool fmWasOn = false;
};
} // namespace ofx::tremolovibratopan
