// OfficinaFX - one mono neural model loaded from a .nam file. GPLv3.
#pragma once

#include <juce_core/juce_core.h>

#include <memory>
#include <optional>

namespace ofx::rig
{
/** Only NamEngine.cpp sees the model library. load() and prepare() allocate (not for the audio thread). */
class NamEngine
{
public:
    /** nullptr and a message in `error` if the file cannot be used. Never throws. */
    static std::unique_ptr<NamEngine> load (const juce::File& file, juce::String& error);
    ~NamEngine();

    /** Sets the largest block and pre-warms the model. */
    void prepare (int maxBlockSize);
    /** Mono, at the model's sample rate; input and output may be the same buffer. Returns false, with silence in
        output, if the model produced a value that is not finite (load the file again to recover). */
    bool process (const float* input, float* output, int numSamples) noexcept;

    /** 48000 if the file does not say. */
    double sampleRate() const noexcept;
    std::optional<double> loudnessDb() const noexcept;

private:
    struct Impl;
    explicit NamEngine (std::unique_ptr<Impl>);
    std::unique_ptr<Impl> impl;
};
} // namespace ofx::rig
