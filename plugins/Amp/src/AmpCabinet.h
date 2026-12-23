// Officina Amp - speaker cabinets: four built-in ones as chains of biquads (low resonance, body dips, presence peaks,
// steep high roll-off), microphone position and distance, and the user impulse response (partitioned convolution).
// Every path has exactly kCabinetDelay samples of latency, so switching between them never changes the delay.
#pragma once

#include "AmpIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/PartitionedConvolver.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::amp
{
inline constexpr int kCabinetDelay = 64;      ///< partition size of the convolver and delay of the IIR paths
inline constexpr double kMaxIrSeconds = 0.1; ///< only the first 100 ms of the impulse response are used

/** One section of a built-in cabinet. `mic`: 0 fixed, 1 presence peak (gain follows the mic position),
    2 high roll-off (frequency follows the mic position). */
struct CabSection
{
    dsp::BiquadType type;
    double freq, q, gainDb;
    int mic;
};

struct CabinetDef
{
    int numSections;
    CabSection sec[10];
    double levelDb;
};

inline const CabinetDef& cabinetDef (int type) noexcept
{
    using T = dsp::BiquadType;
    static const CabinetDef defs[4] = {
        // Open 1x12: airy, mid scoop, upper-mid peak
        { 8,
          { { T::HighPass, 75.0, 0.7, 0.0, 0 },
            { T::Peak, 105.0, 1.1, 4.0, 0 },
            { T::Peak, 420.0, 1.0, -3.0, 0 },
            { T::Peak, 2500.0, 1.1, 4.0, 1 },
            { T::LowPass, 5200.0, 0.55, 0.0, 2 },
            { T::LowPass, 5200.0, 0.80, 0.0, 2 },
            { T::LowPass, 5400.0, 1.10, 0.0, 2 },
            { T::Peak, 900.0, 0.8, 1.0, 0 } },
          2.0 },
        // Combo 2x10: honky, forward upper mids
        { 9,
          { { T::HighPass, 90.0, 0.7, 0.0, 0 },
            { T::Peak, 135.0, 1.2, 3.0, 0 },
            { T::Peak, 380.0, 1.2, -4.0, 0 },
            { T::Peak, 1700.0, 1.0, 3.0, 1 },
            { T::Peak, 3300.0, 2.0, 2.5, 0 },
            { T::LowPass, 5500.0, 0.55, 0.0, 2 },
            { T::LowPass, 5500.0, 0.80, 0.0, 2 },
            { T::LowPass, 5700.0, 1.10, 0.0, 2 },
            { T::Peak, 700.0, 0.9, 1.5, 0 } },
          2.5 },
        // Closed 4x12: tight and heavy, strong low resonance, steep top
        { 8,
          { { T::HighPass, 65.0, 0.7, 0.0, 0 },
            { T::Peak, 85.0, 1.4, 5.0, 0 },
            { T::Peak, 600.0, 1.3, -5.0, 0 },
            { T::Peak, 2200.0, 1.3, 5.0, 1 },
            { T::LowPass, 4300.0, 0.55, 0.0, 2 },
            { T::LowPass, 4300.0, 0.80, 0.0, 2 },
            { T::LowPass, 4500.0, 1.10, 0.0, 2 },
            { T::Peak, 3600.0, 1.5, -2.0, 0 } },
          0.0 },
        // Bass 4x10: extended lows, mid bump, wide top
        { 8,
          { { T::HighPass, 38.0, 0.7, 0.0, 0 },
            { T::Peak, 62.0, 1.0, 4.0, 0 },
            { T::Peak, 250.0, 1.2, -3.0, 0 },
            { T::Peak, 1100.0, 1.0, 3.5, 1 },
            { T::LowPass, 4800.0, 0.55, 0.0, 2 },
            { T::LowPass, 4800.0, 0.80, 0.0, 2 },
            { T::LowPass, 5000.0, 1.10, 0.0, 2 },
            { T::Peak, 2600.0, 1.2, 2.0, 0 } },
          3.5 },
    };
    return defs[std::clamp (type - kCabOpen1x12, 0, 3)];
}

class Cabinet
{
public:
    /** Allocates. Not real-time safe. */
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        convolver.prepare (kCabinetDelay, (int) std::ceil (kMaxIrSeconds * fs) + kCabinetDelay);
        delayMask = 255;
        delay.assign (256, 0.0);
        refMask = 1023;
        refLine.assign (1024, 0.0);
        reset();
        setMicDirect (micPos, micDist);
    }

    void reset() noexcept
    {
        for (auto& b : bq)
            b.reset();
        shelf.reset();
        std::fill (delay.begin(), delay.end(), 0.0);
        std::fill (refLine.begin(), refLine.end(), 0.0);
        dPos = rPos = 0;
        convolver.reset();
    }

    void setType (int t) noexcept
    {
        type = std::clamp (t, 0, (int) kNumCabinets - 1);
        updateCoeffs();
    }
    int getType() const noexcept { return type; }

    /** pos: 0 centre .. 1 edge of the cone; dist 0 close .. 1 far. Grid rate. */
    void setMic (double pos01, double dist01) noexcept
    {
        pos01 = std::clamp (pos01, 0.0, 1.0);
        dist01 = std::clamp (dist01, 0.0, 1.0);
        if (pos01 == micPos && dist01 == micDist)
            return;
        setMicDirect (pos01, dist01);
    }

    /** Non-audio thread, one submitter at a time. False while the previous kernel is still waiting to be picked up. */
    bool submitKernel (const double* taps, int n) { return convolver.submitKernel (taps, n); }
    /** Only while the audio is not running. */
    void setKernelImmediate (const double* taps, int n) { convolver.setKernelImmediate (taps, n); }
    bool kernelIdle() const noexcept { return convolver.isIdle(); }

    /** In and out may be the same array. Latency: exactly kCabinetDelay samples for every type. */
    void process (const float* in, float* out, int n) noexcept
    {
        if (type == kCabFile)
        {
            convolver.process (in, out, n);
            return;
        }
        const CabinetDef* def = type >= kCabOpen1x12 && type <= kCabBass4x10 ? &cabinetDef (type) : nullptr;
        for (int i = 0; i < n; ++i)
        {
            double y = (double) in[i];
            if (def != nullptr)
            {
                for (int s = 0; s < def->numSections; ++s)
                    y = bq[(size_t) s].process (y);
                y = shelf.process (y) * level;
                // one short reflection from the floor
                refLine[(size_t) (rPos & refMask)] = y;
                if (refGain > 0.0)
                {
                    const double rd = refDelay;
                    const int di = (int) rd;
                    const double fr = rd - di;
                    const double a = refLine[(size_t) ((rPos - di) & refMask)];
                    const double b = refLine[(size_t) ((rPos - di - 1) & refMask)];
                    y += refGain * (a + fr * (b - a));
                }
                ++rPos;
            }
            delay[(size_t) (dPos & delayMask)] = y;
            out[i] = (float) delay[(size_t) ((dPos - kCabinetDelay) & delayMask)];
            ++dPos;
        }
    }

private:
    void setMicDirect (double pos01, double dist01) noexcept
    {
        micPos = pos01;
        micDist = dist01;
        updateCoeffs();
    }

    void updateCoeffs() noexcept
    {
        if (type < kCabOpen1x12 || type > kCabBass4x10)
            return;
        const CabinetDef& d = cabinetDef (type);
        for (int s = 0; s < d.numSections; ++s)
        {
            const CabSection& c = d.sec[s];
            double f = c.freq, g = c.gainDb;
            if (c.mic == 1)
                g *= 1.0 - 0.85 * micPos; // the centre of the cone is brighter
            else if (c.mic == 2)
                f *= 1.0 - 0.38 * micPos; // the edge rolls off earlier
            bq[(size_t) s].setCoeffs (dsp::makeBiquadCoeffs (c.type, fs, std::min (f, 0.45 * fs), c.q, g));
        }
        shelf.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::LowShelf, fs, 170.0, 0.7, -7.0 * micDist));
        level = dsp::dbToGain (d.levelDb);
        refGain = 0.30 * micDist;
        refDelay = fs * (0.0006 + 0.0013 * micDist);
    }

    double fs = 44100.0, micPos = 0.35, micDist = 0.15, level = 1.0, refGain = 0.0, refDelay = 40.0;
    int type = kCabClosed4x12;
    dsp::Biquad bq[10], shelf;
    std::vector<double> delay, refLine;
    int delayMask = 255, refMask = 1023, dPos = 0, rPos = 0;
    dsp::PartitionedConvolver convolver;
};
} // namespace ofx::amp
