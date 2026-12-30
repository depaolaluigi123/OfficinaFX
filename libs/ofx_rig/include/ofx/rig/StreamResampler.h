// OfficinaFX - streaming sample rate conversion (windowed sinc, time indexed). GPLv3.
#pragma once

#include <cstdint>
#include <vector>

namespace ofx::rig
{
/** One direction, mono. Output sample k is the input signal at time k / outputRate exactly (no delay in signal
    terms): it can be computed once the input reaches getLookAhead() samples past that time. Positions are computed
    with integer arithmetic (rates are rounded to whole Hz), so the result does not depend on block sizes.
    32 taps at the lower rate, Kaiser beta 9, 256 table phases with linear interpolation. */
class StreamResampler
{
public:
    /** Allocates. maxPush is the largest block later given to push() (every push is followed by pulling all
        that is available). */
    void prepare (double inputRate, double outputRate, int maxPush);
    void reset() noexcept;
    void push (const float* input, int numSamples) noexcept;
    /** Number of output samples that can be computed from the input received so far. */
    int available() const noexcept;
    /** Writes numSamples (<= available()) output samples. */
    void pull (float* output, int numSamples) noexcept;
    /** Input samples needed after an output's time instant. */
    int getLookAhead() const noexcept { return half; }

private:
    std::vector<float> table, ring;
    std::int64_t num = 1, den = 1; // input samples per output sample = num / den
    std::int64_t received = 0, produced = 0;
    double cut = 1.0;
    int half = 16, mask = 0;
};

/** hostRate -> modelRate -> (processing) -> hostRate with a constant integer delay: host output sample n is the
    processed signal at time n - getLatency(). Equal rates: latency 0 and the processing runs in place. */
class RoundTripResampler
{
public:
    /** Allocates. */
    void prepare (double hostRate, double modelRate, int maxHostBlock);
    void reset() noexcept;
    int getLatency() const noexcept { return latency; }
    /** Largest block ever given to the processing function. */
    int getMaxModelBlock() const noexcept { return maxModel; }

    /** fn is called as fn (float* samples, int numSamples) on model rate audio, to be processed in place.
        input and output may be the same buffer; numSamples may exceed maxHostBlock. */
    template <typename Fn>
    void process (const float* input, float* output, int numSamples, Fn&& fn) noexcept
    {
        for (int done = 0; done < numSamples;)
        {
            const int n = numSamples - done < maxHost ? numSamples - done : maxHost;
            if (! resampling)
            {
                for (int i = 0; i < n; ++i)
                    output[done + i] = input[done + i];
                fn (output + done, n);
            }
            else
            {
                down.push (input + done, n);
                const int m = down.available();
                down.pull (model.data(), m);
                if (m > 0)
                    fn (model.data(), m);
                up.push (model.data(), m);
                const int zeros = pendingZeros < n ? pendingZeros : n;
                for (int i = 0; i < zeros; ++i)
                    output[done + i] = 0.0f;
                pendingZeros -= zeros;
                up.pull (output + done + zeros, n - zeros);
            }
            done += n;
        }
    }

    /** Takes over the history of another instance prepared with the same arguments (no allocation). */
    void copyStateFrom (const RoundTripResampler& other) noexcept;

private:
    StreamResampler down, up;
    std::vector<float> model;
    int latency = 0, pendingZeros = 0, maxHost = 1, maxModel = 1;
    bool resampling = false;
};
} // namespace ofx::rig
