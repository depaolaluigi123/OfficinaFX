// OfficinaFX - integer delay line on a pre-allocated circular buffer. GPLv3.
#pragma once

#include <algorithm>
#include <vector>

namespace ofx::dsp
{
class DelayLine
{
public:
    /** Allocates; call outside the audio thread. */
    void prepare (int maxDelaySamples)
    {
        maxDelay = std::max (0, maxDelaySamples);
        int size = 1;
        while (size < maxDelay + 1)
            size <<= 1;
        buffer.assign (static_cast<size_t> (size), 0.0);
        mask = size - 1;
        writePos = 0;
        delay = std::min (delay, maxDelay);
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0);
        writePos = 0;
    }

    void setDelay (int samples) noexcept { delay = std::clamp (samples, 0, maxDelay); }
    int getDelay() const noexcept { return delay; }

    /** Writes x, returns the sample written `delay` samples ago (x itself if delay == 0). */
    double process (double x) noexcept
    {
        buffer[static_cast<size_t> (writePos)] = x;
        const double y = buffer[static_cast<size_t> ((writePos - delay) & mask)];
        writePos = (writePos + 1) & mask;
        return y;
    }

private:
    std::vector<double> buffer;
    int mask = 0, writePos = 0, delay = 0, maxDelay = 0;
};
} // namespace ofx::dsp
