// OfficinaFX Rig Chain - interface of a pedal and factory. GPLv3.
#pragma once

#include "PedalDefs.h"

#include <ofx/dsp/SmoothedParam.h>
#include <ofx/dsp/TempoSync.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace ofx::rigchain
{
/** One pedal, stereo in place. prepare() allocates (never on the audio thread); everything else is
    real-time safe. After reset() the first setKnobs() sets the values at once, later ones are smoothed.
    process() gets blocks of at most `maxBlock` samples; setKnobs() is called before every process(). */
class Pedal
{
public:
    virtual ~Pedal() = default;
    virtual void prepare (double sampleRate, int maxBlock) = 0;
    virtual void reset() = 0;
    virtual void setKnobs (const float* k01, const dsp::HostTempo&) = 0;
    virtual void process (float* left, float* right, int numSamples) = 0;
    virtual int latency() const { return 0; }
    /** Pitch heard by a tuner in Hz; 0 = no note (or not a tuner). */
    virtual float tunerHz() const { return 0.0f; }
};

/** nullptr for Empty, for unknown types and for the NAM pedal (it needs the model slot of its place). */
std::unique_ptr<Pedal> createPedal (int type);

/** Smoothed control with the "first value at once" rule of Pedal. */
class Knob
{
public:
    void prepare (double sampleRate, double ms = 20.0) noexcept { p.prepare (sampleRate, ms); snap = true; }
    void reset() noexcept { snap = true; }
    void set (double v) noexcept
    {
        if (snap)
            p.setCurrent (v);
        else
            p.setTarget (v);
        snap = false;
    }
    double next() noexcept { return p.next(); }
    double value() const noexcept { return p.getCurrent(); }
    double target() const noexcept { return p.getTarget(); }

private:
    dsp::SmoothedParam p;
    bool snap = true;
};

inline double dbGain (double db) noexcept { return std::pow (10.0, db / 20.0); }
} // namespace ofx::rigchain
