// OfficinaFX Rig Chain - step clock of the rhythmic pedals. GPLv3.
#pragma once

#include <ofx/dsp/TempoSync.h>

#include <algorithm>
#include <cmath>

namespace ofx::rigchain
{
/** Position counted in steps of a given length in beats. While the host plays it follows the host
    position; otherwise it runs on its own at the host tempo (120 if there is none). */
class StepClock
{
public:
    static constexpr double kBeats[5] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 }; ///< 1/4, 1/8, 1/8T, 1/16, 1/32

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        reset();
    }
    void reset() noexcept
    {
        beats = 0.0;
        lastPpq = -1.0e18;
    }
    void set (const dsp::HostTempo& t, double stepBeats) noexcept
    {
        increment = std::clamp (t.bpm, 20.0, 999.0) / 60.0 / fs;
        step = stepBeats;
        // lock once per host block: a second segment of the same block keeps running
        if (t.playing && t.hasPpq && t.ppq != lastPpq)
        {
            beats = t.ppq;
            lastPpq = t.ppq;
        }
    }
    /** The position of this sample, then advances. */
    double next() noexcept
    {
        const double p = beats / step + 1.0e-9;
        beats += increment;
        return p;
    }

private:
    double fs = 44100.0, beats = 0.0, increment = 0.0, step = 1.0, lastPpq = -1.0e18;
};
} // namespace ofx::rigchain
