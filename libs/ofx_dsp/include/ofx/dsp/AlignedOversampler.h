// OfficinaFX - linear-phase oversampler (stereo) whose latency is a whole number of samples (uses JUCE). GPLv3.
//
// For plugins that add the result of the oversampled stage to the delayed input: both must line up at every frequency. With several stages the
// half-band filters leave a fraction of a sample; a fractional delay (all-pass) would bend the phase of the treble.
// Here the rest is a plain delay of a few samples at the oversampled rate, which is exact.
#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cmath>
#include <memory>

namespace ofx::dsp
{
class AlignedOversampler
{
public:
    /** Allocates. `stages`: 0 = 1x, 1 = 2x, 2 = 4x. */
    void prepare (int maxBlockSize, int stages)
    {
        engine.reset();
        latency = extra = 0;
        if (stages > 0)
        {
            engine = std::make_unique<juce::dsp::Oversampling<float>> (
                (size_t) 2, (size_t) stages, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, false);
            engine->initProcessing ((size_t) maxBlockSize);
            const double exact = (double) engine->getLatencyInSamples();
            latency = (int) std::ceil (exact - 1.0e-3);
            extra = juce::jlimit (0, kMaxExtra, (int) std::lround (((double) latency - exact) * (double) (1 << stages)));
        }
        reset();
    }

    int getLatencySamples() const noexcept { return latency; }

    void reset() noexcept
    {
        if (engine != nullptr)
            engine->reset();
        for (auto& h : held)
            h.fill (0.0f);
    }

    juce::dsp::AudioBlock<float> upsample (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        return engine != nullptr ? engine->processSamplesUp (block) : block;
    }

    /** `up` is the block returned by upsample(), processed in place. */
    void downsample (juce::dsp::AudioBlock<float> up, juce::dsp::AudioBlock<float> block) noexcept
    {
        if (engine == nullptr)
            return;
        if (extra > 0)
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                float* x = up.getChannelPointer (c);
                auto& h = held[c];
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                {
                    const float out = h[(size_t) extra - 1];
                    for (size_t k = (size_t) extra - 1; k > 0; --k)
                        h[k] = h[k - 1];
                    h[0] = x[i];
                    x[i] = out;
                }
            }
        engine->processSamplesDown (block);
    }

private:
    static constexpr int kMaxExtra = 4;
    std::unique_ptr<juce::dsp::Oversampling<float>> engine;
    std::array<std::array<float, (size_t) kMaxExtra>, 2> held {};
    int latency = 0, extra = 0;
};
} // namespace ofx::dsp
