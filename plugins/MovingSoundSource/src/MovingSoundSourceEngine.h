// Officina Moving Sound Source - moving-source engine: path, run state machine, distance cues, room. GPLv3.
#pragma once

#include "MovingSoundSourceCommon.h"
#include "MovingSoundSourceIds.h"

#include <ofx/dsp/Fdn.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/TempoSync.h>

#include <atomic>

namespace ofx::movingsoundsource
{
struct Params
{
    util::Path path;
    double trackTime = 2.0; // seconds (used when sync == 0)
    int sync = 0;
    double centerPct = 50.0;
    int direction = kForward;
    int trigger = kManual;
    bool pad = false;
    double trigThresholdDb = -30.0;
    double scaleMetres = 30.0;
    double gainAmt = 1.0, panAmt = 1.0, pitchAmt = 1.0, airAmt = 0.5, reverbAmt = 0.3;
    double reverbTime = 0.8, reverbBright = 0.5, outGain = 1.0;
    bool mono = false;
};

struct BlockMeters
{
    double outPeak[2] = { 0.0, 0.0 };
};

class Engine
{
public:
    static constexpr double kSpeedOfSound = 343.0;
    static constexpr double kMaxSeconds = 2.6; // longest propagation delay: 2.83 world units * 300 m / 343 m/s

    void prepare (double sampleRate, bool padNow);
    void process (const Params& p, const dsp::HostTempo& tempo, float* l, float* r, int n, BlockMeters& m);
    /** Clears delays, reverb, filters and the run in progress (no allocation). */
    void reset() noexcept;

    // Published for the editor / tests (written by the audio thread, relaxed atomics).
    std::atomic<float> dotX { -1.0f }, dotY { 0.3f };
    std::atomic<bool> running { false };
    std::atomic<int> runCount { 0 };

private:
    double positionU (const Params& p) noexcept;
    void startRun() noexcept;

    double fs = 44100.0;
    dsp::FractionalDelay delay[2];
    dsp::Fdn fdn;
    double lp1[2][2] = {};
    double legLen = 88200.0, centre = 0.5, uc = 0.5;
    double runPos = 0.0;
    bool isRunning = false, hasRun = false;
    double finalU = 0.0;
    bool lastPad = false, lastPlaying = false, armed = true;
    double levelEnv = 0.0;
    double delayNow = 2.0;
    bool delayInit = false;
    double gainSm = 1.0, panSm = 0.0, smoothCoef = 0.99;
    double lastRt = -1.0, lastBright = -1.0;
    bool fdnWasOn = false;
    Params cur;
};
} // namespace ofx::movingsoundsource
