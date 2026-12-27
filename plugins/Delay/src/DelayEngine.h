// Officina Delay - DSP engine: Single, Ping-pong, Multi-tap and Multiband delays. GPLv3.
#pragma once

#include "DelayCommon.h"
#include "DelayIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>

#include <array>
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
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
    double duckReduction = 0.0; ///< largest ducking this block, 0..1
};

/** Per-repeat colouration: Analog (soft saturation + darkening), Tape (saturation + softer top),
    LoFi (sample-rate and bit-depth reduction). Digital leaves the signal untouched. */
class CharacterStage
{
public:
    void prepare (double fs) noexcept
    {
        analogLp.prepare (fs, 4500.0);
        tapeLp.prepare (fs, 6500.0);
        holdPeriod = std::max (2, (int) std::lround (fs / 11025.0));
        reset();
    }
    void reset() noexcept
    {
        analogLp.reset();
        tapeLp.reset();
        held = 0.0;
        counter = 0;
    }
    double process (double x, int type) noexcept
    {
        switch (type)
        {
            case kAnalog: return analogLp.process (std::tanh (1.4 * x) / 1.4);
            case kTape: return tapeLp.process (std::tanh (1.2 * x) / 1.2);
            case kLoFi:
                if (counter == 0)
                    held = std::round (std::clamp (x, -4.0, 4.0) * 127.0) / 127.0;
                counter = (counter + 1) % holdPeriod;
                return held;
            default: return x;
        }
    }

private:
    util::LowPass1 analogLp, tapeLp;
    double held = 0.0;
    int counter = 0, holdPeriod = 4;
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

/** Plays the last stretch of a delay line backwards: two grains half a stretch apart with sin^2 windows, which
    add up to one. A new length starts a second pair that takes over from the first, so it never jumps. */
class ReverseReader
{
public:
    void prepare (double sampleRate) noexcept
    {
        fadeStep = 1.0 / (0.030 * sampleRate);
        reset();
    }
    void reset() noexcept
    {
        bank = {};
        fade = -1.0;
    }
    /** `length` in samples; `mod` is added to the read position. */
    double process (const dsp::FractionalDelay& line, double length, double mod) noexcept
    {
        if (bank[0].length <= 0.0)
            bank[0] = { length, 0.0 };
        else if (fade < 0.0 && std::abs (length - bank[0].length) > 0.5)
        {
            bank[1] = { length, 0.0 };
            fade = 0.0;
        }
        double y = bank[0].read (line, mod);
        if (fade >= 0.0)
        {
            fade += fadeStep;
            y += std::min (fade, 1.0) * (bank[1].read (line, mod) - y);
            if (fade >= 1.0)
            {
                bank[0] = bank[1];
                fade = -1.0;
            }
        }
        return y;
    }

private:
    struct Bank
    {
        double length = 0.0, age = 0.0;
        double read (const dsp::FractionalDelay& line, double mod) noexcept
        {
            const double s = std::sin (dsp::kPi * age / length);
            double other = age + 0.5 * length;
            if (other >= length)
                other -= length;
            const double w = s * s;
            const double y = w * line.read (std::max (2.0, 2.0 * age + 1.0 + mod))
                             + (1.0 - w) * line.read (std::max (2.0, 2.0 * other + 1.0 + mod));
            age += 1.0;
            if (age >= length)
                age -= length;
            return y;
        }
    };
    std::array<Bank, 2> bank {};
    double fade = -1.0, fadeStep = 0.001;
};

class Engine
{
public:
    static constexpr double kMaxTimeSeconds = 4.0;

    void prepare (double sampleRate);
    void reset();
    void process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                  BlockMeters& meters);

private:
    double timeToSamples (double ms, int sync, const dsp::HostTempo& tempo) const noexcept;
    double maxDelay() const noexcept { return maxDelaySamples; }
    double clampDelay (double d) const noexcept { return std::clamp (d, 2.0, maxDelaySamples); }
    void configureLoops (const Params& p) noexcept;
    void clearEngineState (int engine);

    // ---- per-engine sample processing; each returns the wet signal for this sample
    void processStereo (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept;
    void processMultiTap (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept;
    void processMultiband (const Params& p, double inL, double inR, double& wetL, double& wetR) noexcept;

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
        ReverseReader backwards;
        LoopState loop;
        double delaySm = 0.0, wowPhase = 0.0, flutterPhase = 0.0;
    };
    std::array<StereoChan, 2> chan;
    double modPhase = 0.0;
    double reverseMix = 0.0, reverseStep = 0.001; ///< 0 = forwards, 1 = backwards (cross faded)
    std::array<double, 2> latchedDelay { 0.0, 0.0 };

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
