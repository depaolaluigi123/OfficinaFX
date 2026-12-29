// Officina Delay - DSP engine: Single, Ping-pong, Multi-tap, Multiband, Tape, Drum, Diffuse and Oil Can delays. GPLv3.
#pragma once

#include "DelayCommon.h"
#include "DelayIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/DelayBlocks.h>
#include <ofx/dsp/Diffuser.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>

#include <array>
#include <atomic>
#include <vector>

namespace ofx::delay
{
struct TapParams
{
    bool on = false;
    double timeMs = 100.0;
    int sync = 0;
    double gain = 1.0; ///< linear
    double pan = 0.0;  ///< -1 .. +1
    int filter = kFilterOff;
    double freq = 1000.0;
};

struct BandParams
{
    bool mute = false;
    double timeMs = 300.0;
    int sync = 0;
    double feedback = 0.3; ///< 0 .. 1.1
    double gain = 1.0;     ///< linear
    double cross = 0.0;    ///< 0 .. 1 share of the feedback sent to the other channel
    double modRate = 0.5;
    double modDepthMs = 0.0;
};

struct Params
{
    int engine = kSingle;
    double timeMs = 350.0;
    int sync = 0;
    double feedback = 0.35; ///< 0 .. 1.1
    double mix = 0.3;       ///< 0 .. 1
    double outGain = 1.0;   ///< linear
    double hiPass = 20.0, loPass = 20000.0;
    int character = kDigital;
    bool modOn = false;       ///< switches modDepthMs and the depths of the bands
    bool modMono = false;     ///< both channels move together, so their sum has no comb filter
    double modRate = 0.5, modDepthMs = 0.0;
    double width = 1.0; ///< 0 .. 2
    bool phaseL = false, phaseR = false, freeze = false;
    bool reverse = false;     ///< repeats played backwards (single and ping-pong)
    double duck = 0.0;        ///< 0 .. 1
    double duckReleaseMs = 300.0;
    double offset = 1.0;      ///< right/left time ratio (ping-pong)
    bool snap = false;
    std::array<TapParams, kNumTaps> taps;
    TapParams fbTap;
    int fbSource = 6; ///< 0..5 = tap 1..6, 6 = feedback tap
    double split1 = 200.0, split2 = 2000.0;
    std::array<BandParams, kNumBands> bands;
    bool mono = false;
    double diffusion = 0.6; ///< 0 .. 1 (Diffuse)
    std::array<bool, kNumHeads> heads { true, true, true, true }; ///< playback heads of the machines
    int recordHead = kRecordShort;                                 ///< active record head of tape and drum
    std::array<double, kNumHeads> headLevel { 1.0, 0.8, 0.65, 0.5 }; ///< tape and drum, 0 .. 1
    std::array<double, kNumHeads> headPan { -0.5, 0.5, -0.5, 0.5 };   ///< tape and drum, -1 .. +1
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
    double duckReduction = 0.0; ///< largest ducking this block, 0..1
};

/** Per-repeat colouration: Analog Drive (soft saturation + darkening), Tape (saturation + softer top),
    LoFi (sample-rate and bit-depth reduction), Analog BBD (bucket brigade). Digital leaves the signal untouched. */
class CharacterStage
{
public:
    void prepare (double fs) noexcept
    {
        analogLp.prepare (fs, 4500.0);
        tapeLp.prepare (fs, 6500.0);
        lofi.prepare (fs);
        bbd.prepare (fs);
        reset();
    }
    void reset() noexcept
    {
        analogLp.reset();
        tapeLp.reset();
        lofi.reset();
        bbd.reset();
    }
    /** `delaySamples` is the current delay time (the bucket brigade depends on it). */
    double process (double x, int type, double delaySamples) noexcept
    {
        switch (type)
        {
            case kAnalog: return analogLp.process (std::tanh (1.4 * x) / 1.4);
            case kTape: return tapeLp.process (std::tanh (1.2 * x) / 1.2);
            case kLoFi: return lofi.process (x);
            case kBbd: return bbd.process (x, delaySamples);
            default: return x;
        }
    }

private:
    util::LowPass1 analogLp, tapeLp;
    dsp::LoFiStage lofi;
    dsp::BbdStage bbd;
};

/** High-pass and low-pass in a feedback loop (inactive at their extreme settings). */
class LoopFilter
{
public:
    void prepare (double fs) noexcept
    {
        hp.prepare (fs);
        lp.prepare (fs);
        configure (20.0, 20000.0);
    }
    void reset() noexcept
    {
        hp.reset();
        lp.reset();
    }
    void configure (double hiHz, double loHz) noexcept
    {
        if (hiHz != lastHi)
        {
            lastHi = hiHz;
            hpOn = hiHz > 25.0;
            hp.set (dsp::SvfFilter::Mode::HighPass, hiHz, 0.7071);
        }
        if (loHz != lastLo)
        {
            lastLo = loHz;
            lpOn = loHz < 19000.0;
            lp.set (dsp::SvfFilter::Mode::LowPass, loHz, 0.7071);
        }
    }
    double process (double x) noexcept
    {
        if (hpOn)
            x = hp.process (x);
        if (lpOn)
            x = lp.process (x);
        return x;
    }

private:
    dsp::SvfFilter hp, lp;
    double lastHi = -1.0, lastLo = -1.0;
    bool hpOn = false, lpOn = false;
};

/** One feedback loop element: filters, DC blocker and soft limiter (all feedback is bounded). */
struct LoopState
{
    LoopFilter filter;
    util::DcBlocker dc;
    CharacterStage character;

    void prepare (double fs) noexcept
    {
        filter.prepare (fs);
        dc.prepare (fs);
        character.prepare (fs);
    }
    void reset() noexcept
    {
        filter.reset();
        dc.reset();
        character.reset();
    }
    /** `raw` is the unprocessed delay output, `wet` the coloured one. */
    double feedback (double wet, double raw, double gain, bool freeze) noexcept
    {
        if (freeze)
            return util::softLimit (dc.process (raw));
        return util::softLimit (dc.process (filter.process (wet * gain)));
    }
};

class Engine
{
public:
    static constexpr double kMaxTimeSeconds = 4.0;

    void prepare (double sampleRate);
    void reset();
    void process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                  BlockMeters& meters);

    // ---- machine state for the editor (safe to read from any thread)
    float getMachinePhase() const noexcept { return shownPhase.load (std::memory_order_relaxed); }
    float getSurfaceLevel (int i) const noexcept { return surface[(size_t) i].load (std::memory_order_relaxed); }

private:
    double timeToSamples (double ms, int sync, const dsp::HostTempo& tempo) const noexcept;
    double maxDelay() const noexcept { return maxDelaySamples; }
    double clampDelay (double d) const noexcept { return std::clamp (d, 2.0, maxDelaySamples); }
    double clampHead (double d) const noexcept { return std::clamp (d, 2.0, 2.0 * maxDelaySamples); } ///< the machines
    void configureLoops (const Params& p) noexcept;
    void clearEngineState (int engine);

    // ---- per-engine sample processing; each returns the wet signal for this sample
    void processStereo (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept;
    void processMultiTap (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept;
    void processMultiband (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept;
    void processMachine (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept;
    void recordSurface (float level, double headPos) noexcept;
    void eraseSurface (double headPos) noexcept;
    void clearSurface() noexcept;

    double fs = 44100.0, maxDelaySamples = 1000.0, smoothCoeff = 0.999;
    std::array<double, 2> stereoTarget { 0.0, 0.0 };
    std::array<double, kNumTaps + 1> tapTarget {};
    std::array<double, kNumBands> bandTarget {};
    bool firstBlock = true, wasFrozen = false;
    int lastEngine = -1;

    // Single / ping-pong
    struct StereoChan
    {
        dsp::FractionalDelay line;
        dsp::ReverseReader backwards;
        LoopState loop;
        double delaySm = 0.0, wowPhase = 0.0, flutterPhase = 0.0;
        util::LowPass1 drumLp, drumLow; ///< drum tone: top and low cut
        dsp::SvfFilter oilTop;          ///< oil can tone
        util::LowPass1 oilLow;
        dsp::Diffuser diffuser;
    };
    std::array<StereoChan, 2> chan;
    double modPhase = 0.0;
    double reverseMix = 0.0, reverseStep = 0.001; ///< 0 = forwards, 1 = backwards (cross faded)
    std::array<double, 2> latchedDelay { 0.0, 0.0 };

    // Tape and drum (they share the two lines of `chan`)
    std::array<double, kNumHeads> headGain {};
    std::array<double, kNumHeads> headVol {}, headLeft {}, headRight {}; ///< tape and drum: volume and pan gains
    std::array<double, kNumHeads> headLeftTarget {}, headRightTarget {};
    double shortMix = 0.0, shortStep = 0.001; ///< 0 = long record head, 1 = short (cross faded)
    double modMix = 0.0, modStep = 0.001;     ///< the modulation switch, faded
    double modSpread = 0.25, spreadStep = 1.0e-5; ///< lead of the right channel in cycles, 0 = mono (gliding)
    double motorCoeff = 0.999, headCoeff = 0.999;
    double diffusionSm = 0.6;
    double machinePhase = 0.0, drumFlutterPhase = 0.0; ///< machine position in turns
    int lastSegment = -1, lastErased = -1, lastRecord = -1;
    std::atomic<float> shownPhase { 0.0f };
    std::array<std::atomic<float>, kNumSurfaceSegments> surface {};

    // Multi-tap
    dsp::FractionalDelay tapLine;
    struct TapState
    {
        double delaySm = 0.0;
        CharacterStage character;
        dsp::SvfFilter filter;
        int filterType = -1;
        double filterFreq = -1.0;
        double latched = 0.0;
    };
    std::array<TapState, kNumTaps + 1> tapState;
    LoopState tapLoop;
    double tapModPhase = 0.0;

    // Multiband
    std::array<dsp::Crossover, 2> crossover;
    struct BandChan
    {
        dsp::FractionalDelay line;
        LoopState loop;
    };
    std::array<std::array<BandChan, 2>, kNumBands> band;
    std::array<double, kNumBands> bandDelaySm {}, bandLatched {}, bandModPhase {};
    double lastSplit1 = -1.0, lastSplit2 = -1.0;

    // common output stage
    dsp::SmoothedParam mixSm, gainSm;
    double duckEnv = 0.0;
    double tapePhaseWow = 0.0, tapePhaseFlutter = 0.0;
    BlockMeters* currentMeters = nullptr;
};
} // namespace ofx::delay
