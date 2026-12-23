// OfficinaFX - oversampling wrapper around juce::dsp::Oversampling (uses JUCE). GPLv3.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>

namespace ofx::dsp
{
/** 1x / 2x / 4x / 8x oversampling with polyphase IIR (low CPU, non-linear phase) or linear-phase FIR
    half-band filters. Typical use inside processBlock:

        auto up = os.upsample (juce::dsp::AudioBlock<float> (buffer));   // factor x samples
        ...process `up` (non-linear stage)...
        os.downsample (juce::dsp::AudioBlock<float> (buffer));

    The latency (in samples at the base rate) must be added to the plugin latency: getLatencySamples(). */
class Oversampler
{
public:
    enum class Filter { PolyphaseIir, LinearPhaseFir };

    /** Allocates; call from prepareToPlay(). `factor` is 1, 2, 4 or 8. */
    void prepare (int numChannels, int maxBlockSize, int factor, Filter filter = Filter::PolyphaseIir,
                  bool maxQuality = true)
    {
        factorValue = factor >= 8 ? 8 : factor >= 4 ? 4 : factor >= 2 ? 2 : 1;
        channels = numChannels;
        passThrough.setSize (numChannels, maxBlockSize);
        passThrough.clear();
        engine.reset();
        if (factorValue > 1)
        {
            const int stages = factorValue == 2 ? 1 : factorValue == 4 ? 2 : 3;
            engine = std::make_unique<juce::dsp::Oversampling<float>> (
                (size_t) numChannels, (size_t) stages,
                filter == Filter::PolyphaseIir ? juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR
                                               : juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
                maxQuality, true);
            engine->initProcessing ((size_t) maxBlockSize);
        }
    }

    int getFactor() const noexcept { return factorValue; }

    /** Latency in samples at the base (non-oversampled) rate; integer. */
    int getLatencySamples() const noexcept
    {
        return engine != nullptr ? (int) std::lround (engine->getLatencyInSamples()) : 0;
    }

    void reset() noexcept
    {
        if (engine != nullptr)
            engine->reset();
    }

    /** Returns the oversampled block (numChannels x numSamples * factor), valid until the next call. */
    juce::dsp::AudioBlock<float> upsample (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        if (engine == nullptr)
        {
            auto view = juce::dsp::AudioBlock<float> (passThrough).getSubBlock (0, block.getNumSamples());
            view.copyFrom (block);
            return view;
        }
        return engine->processSamplesUp (block);
    }

    /** Writes the filtered, decimated result into `block` (the same block that was passed to upsample). */
    void downsample (juce::dsp::AudioBlock<float>& block) noexcept
    {
        if (engine == nullptr)
        {
            block.copyFrom (juce::dsp::AudioBlock<float> (passThrough).getSubBlock (0, block.getNumSamples()));
            return;
        }
        engine->processSamplesDown (block);
    }

private:
    std::unique_ptr<juce::dsp::Oversampling<float>> engine;
    juce::AudioBuffer<float> passThrough;
    int factorValue = 1, channels = 2;
};
} // namespace ofx::dsp
