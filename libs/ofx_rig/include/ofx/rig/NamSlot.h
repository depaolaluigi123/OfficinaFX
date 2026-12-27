// OfficinaFX - a .nam model: file, background loading and real-time processing, stereo. GPLv3.
#pragma once

#include <ofx/rig/SlotStatus.h>

#include <juce_core/juce_core.h>

#include <functional>
#include <memory>

namespace ofx::rig
{
/** Holds one neural model. Construction is cheap; all slots share one loader thread.

    Threads: process() and reset() belong to the audio thread and never allocate, lock or touch files. Everything
    else is for non-audio threads; prepare() must not overlap process() (the host's usual contract). A new file is
    swapped in with a 10 ms fade out and in. Without content the audio passes unchanged. */
class NamSlot
{
public:
    using Status = SlotStatus;

    NamSlot();
    ~NamSlot();

    /** Loads in the background. An empty File is the same as clearFile(). */
    void setFile (const juce::File& file);
    void clearFile();
    juce::File getFile() const;
    Status getStatus() const;

    /** Loads synchronously if a file is set and not loaded yet, so offline renders are right from sample 0. */
    void prepare (double hostRate, int maxBlockSize);
    /** Waits for a pending background load (offline rendering, tests). False on timeout. */
    bool waitUntilLoaded (int timeoutMs = 10000) const;

    void reset() noexcept;
    /** In place. right may be nullptr (mono). */
    void process (float* left, float* right, int numSamples) noexcept;

    /** 0 if the model runs at the host rate, else the constant delay of the two resamplers (see onChange). */
    int getLatency() const noexcept;

    /** Called on the message thread when the status or the latency changes. */
    std::function<void()> onChange;

    struct Impl;

private:
    std::shared_ptr<Impl> impl;
};
} // namespace ofx::rig
