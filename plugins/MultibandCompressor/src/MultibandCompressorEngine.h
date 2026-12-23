// Officina Multiband Compressor - DSP engine (no JUCE dependency).
#pragma once

#include "MultibandCompressorIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/DelayLine.h>
#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>

#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace ofx::multibandcompressor
{
struct BandParams
{
    float thr = -20.0f, range = 0.0f, ratio = 3.0f, attack = 10.0f, release = 150.0f, gain = 0.0f;
    bool solo = false, bypass = false, mute = false;
    int sc = kScBand;
};

struct DynParams
{
    bool on = false;
    float freq = 1000.0f, q = 1.0f, thr = -20.0f, range = 0.0f, attack = 10.0f, release = 150.0f, gain = 0.0f;
    bool solo = false;
};

struct Params
{
    int bands = 4, xoverMode = kMinimumPhase;
    float xover[5] { 120.0f, 600.0f, 2500.0f, 7000.0f, 14000.0f };
    float knee = 6.0f;
    int releaseMode = kManual, character = kClean, scSource = kInternal;
    float lookahead = 0.0f, outGain = 0.0f, mix = 100.0f;
    BandParams band[kMaxBands];
    DynParams dyn[kNumDyn];
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] { 0.0, 0.0 };
    double outPeak[2] { 0.0, 0.0 };
    double bandGainDb[kMaxBands] { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    double dynGainDb[kNumDyn] { 0.0, 0.0 };
};

class Engine
{
public:
    static constexpr double kOutputLimit = 63.0;
    static constexpr double kMaxLookaheadMs = 10.0;

    Engine() = default;
    ~Engine();

    /** Latency of the linear-phase crossover in samples (fixed for a sample rate). */
    static int linearLatency (double sampleRate) noexcept;
    static int lookaheadSamples (float lookaheadMs, double sampleRate) noexcept;
    /** Crossover frequencies made ascending with at least 1/3 octave between them (size 5). */
    static void effectiveCrossovers (const Params& p, double sampleRate, double* out) noexcept;

    /** Allocates. Call from prepareToPlay only. */
    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    /** scL/scR may be null (internal key). Returns false if the state had to be reset. */
    bool process (const Params& params, float* left, float* right, const float* scL, const float* scR, int n,
                  BlockMeters& meters) noexcept;

private:
    struct HoldPeak
    {
        void prepare (double sampleRate) noexcept
        {
            fs = sampleRate;
            decay = std::exp (-1.0 / (0.010 * fs));
            setHoldMs (10.0);
            reset();
        }
        void reset() noexcept { p = 0.0; left = 0; }
        void setHoldMs (double ms) noexcept { hold = std::max (1, (int) std::lround (ms * 0.001 * fs)); }
        double process (double a) noexcept
        {
            if (a >= p)
            {
                p = a;
                left = hold;
            }
            else if (left > 0)
                --left;
            else
                p *= decay;
            if (p < 1.0e-12)
                p = 0.0;
            return p;
        }
        double fs = 44100.0, decay = 0.0, p = 0.0;
        int hold = 441, left = 0;
    };

    struct GainRing
    {
        void prepare (int maxDelay)
        {
            int size = 4;
            while (size < maxDelay + 2)
                size <<= 1;
            data.assign ((size_t) size, 0.0f);
            mask = size - 1;
            pos = 0;
        }
        void reset() noexcept { std::fill (data.begin(), data.end(), 0.0f); pos = 0; }
        double process (double v, int delay) noexcept
        {
            data[(size_t) pos] = (float) v;
            const double out = data[(size_t) ((pos - delay) & mask)];
            pos = (pos + 1) & mask;
            return out;
        }
        std::vector<float> data;
        int mask = 3, pos = 0;
    };

    struct BandState
    {
        HoldPeak env;
        GainRing ring;
        ofx::dsp::Biquad smoothLp;
        ofx::dsp::SmoothedParam staticGain;
        double gain = 0.0, compSeconds = 0.0;
    };

    struct DynState
    {
        std::array<ofx::dsp::SvfFilter, 2> detector, bell, listen;
        HoldPeak env;
        GainRing ring;
        ofx::dsp::SmoothedParam staticGain;
        double gain = 0.0, appliedGain = 1.0e9, freqApplied = 0.0, qApplied = 0.0;
        int updateTimer = 0;
    };

    void applyParams (const Params& p) noexcept;
    void startWorker();
    void stopWorker();
    void workerLoop();
    double gainTarget (double level, double thr, double ratio, double range, double knee) const noexcept;

    double fs = 44100.0;
    int maxBlock = 512;
    bool initialised = false;
    Params cur;
    int bandsApplied = 0, linLatency = 0, lookaheadApplied = 0;
    std::array<double, 5> xoverApplied { 0, 0, 0, 0, 0 };
    bool linearActive = false;

    // crossovers
    std::array<ofx::dsp::Crossover, 2> audioXo, detXo;
    ofx::dsp::LinearPhaseCrossover linear;
    std::array<std::atomic<double>, 5> linearTarget;
    std::thread worker;
    std::mutex designMutex;
    std::atomic<bool> quit { false }, linearReady { false };

    // delays
    std::array<ofx::dsp::DelayLine, 2> inputDelay, dryDelay;

    std::array<BandState, kMaxBands> band;
    std::array<DynState, kNumDyn> dyn;
    ofx::dsp::SmoothedParam mixSm, outSm;

    // block scratch
    std::vector<double> xs[2], scs[2], dly[2];
    std::vector<float> dlyF[2], linOut[2 * kMaxBands];
};
} // namespace ofx::multibandcompressor
