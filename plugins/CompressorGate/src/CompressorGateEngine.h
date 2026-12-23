// Officina Compressor Gate - DSP engine (no JUCE dependency).
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/DelayLine.h>
#include <ofx/dsp/LevelDetector.h>
#include <ofx/dsp/SmoothedParam.h>

#include <array>

namespace ofx::compressorgate
{
enum FilterMode { kWideband = 0, kSidechainOnly, kSplit };
enum FilterType { kLowPass = 0, kHighPass, kBandPass, kNotch };
enum KeyMode { kLinked = 0, kLeft, kRight, kDual };
enum DetectorMode { kPeak = 0, kRms };
enum GateModeType { kGate = 0, kExpander };

/** Snapshot of all parameters, in real units. */
struct Params
{
    float inGainL = 0.0f, inGainR = 0.0f;
    bool compOn = true;
    float threshold = -18.0f, ratio = 3.0f, knee = 6.0f;
    float attack = 5.0f, release = 120.0f, autoRelease = 0.0f;
    float makeup = 0.0f;
    bool autoMakeup = false;
    bool gateOn = false;
    int gateMode = kGate;
    float gateOpen = -50.0f, gateClose = -56.0f, gateRange = -40.0f, expRatio = 2.0f;
    float gateAttack = 1.0f, gateHold = 20.0f, gateRelease = 150.0f;
    int filterMode = kWideband, filterType = kHighPass;
    float filterFreq = 1000.0f, filterQ = 0.707f;
    bool listen = false;
    bool externalSidechain = false;
    int keyMode = kLinked;
    bool lookahead = false;
    int detector = kPeak;
    float mix = 100.0f; // percent
    float outGain = 0.0f;
    bool mono = false;
};

/** Values gathered while processing one block (for the meters). dB, reductions positive. */
struct BlockMeters
{
    double inPeak[2] { 0.0, 0.0 };  // linear
    double outPeak[2] { 0.0, 0.0 }; // linear
    double compReductionDb = 0.0;
    double gateReductionDb = 0.0;
    double detectorDb = -200.0;
    bool gateOpen = false;
};

class Engine
{
public:
    static constexpr double kLookaheadSeconds = 0.002;
    /** Hard safety limit on the output samples (about +36 dBFS). */
    static constexpr double kOutputLimit = 63.0;

    static int lookaheadSamples (double sampleRate) noexcept;

    /** Allocates. Call from prepareToPlay only. */
    void prepare (double sampleRate);
    void reset() noexcept;

    /** Processes n samples in place. scL/scR are the external sidechain (both null if not
        available). Returns false when a non-finite value was detected: the state has then been
        reset and the block silenced. */
    bool process (const Params& params, float* left, float* right, const float* scL, const float* scR,
                  int n, BlockMeters& meters) noexcept;

private:
    struct Slot
    {
        double compGain = 0.0; // dB (<= 0 for compression)
        double gateGain = 0.0; // dB (<= 0)
        double compSeconds = 0.0;
        bool gateIsOpen = false;
        int holdLeft = 0;
    };

    void applyParams (const Params& p) noexcept;
    void updateFilterCoefficients() noexcept;
    double runSlot (Slot& slot, double levelDb, double thr, double ratio, double knee, double makeupDb) noexcept;

    double fs = 44100.0;
    bool initialised = false;
    Params cur;

    // smoothed values
    std::array<dsp::SmoothedParam, 2> inGain;
    dsp::SmoothedParam outGain, mix, makeup, threshold, ratio, knee, filterFreq, filterQ;

    // dsp blocks
    std::array<dsp::Biquad, 2> scFilter, audioFilter;
    std::array<dsp::DelayLine, 2> delay;
    std::array<dsp::LevelDetector, 2> detector;
    std::array<Slot, 2> slots;

    // per-block constants
    double attackCoeff = 0.0, gateGrowCoeff = 0.0, gateShrinkCoeff = 0.0;
    int holdSamples = 0;
    double gateOpenDb = -50.0, gateCloseDb = -56.0;
    int coefCounter = 0;
    bool filterDirty = true;
};
} // namespace ofx::compressorgate
